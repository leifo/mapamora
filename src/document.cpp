#include "document.h"

#include <QFile>
#include <QFileInfo>
#include <QXmlStreamReader>

namespace mapamora {
namespace {
constexpr qint64 maxBytes = 16 * 1024 * 1024;
constexpr int maxNodes = 20000;
constexpr int maxDepth = 192;
constexpr int maxText = 65536;

class Parser {
    QXmlStreamReader xml;
    Document doc;

    bool fail(const QString& message) {
        xml.raiseError(message);
        return false;
    }

    // Only structural XML is interpreted. There is no HTML renderer, script
    // loader or resource resolver. Rich labels are reduced to plain text.
    bool next() {
        xml.readNext();
        if (xml.isDTD() || xml.isEntityReference() || xml.isProcessingInstruction())
            return fail("DTD, externe Entitäten und Verarbeitungsanweisungen sind deaktiviert.");
        return !xml.hasError();
    }

    bool extra(QString* label = nullptr) {
        int depth = 1;
        while (depth && !xml.atEnd()) {
            if (!next()) return false;
            if (xml.isStartElement()) {
                if (++depth > maxDepth) return fail("XML-Verschachtelung zu tief.");
                if (label && (xml.name() == u"br" || xml.name() == u"p" || xml.name() == u"li")
                        && !label->isEmpty() && !label->endsWith('\n'))
                    label->append('\n');
            } else if (xml.isEndElement()) {
                --depth;
            } else if (label && xml.isCharacters() && !xml.isWhitespace()) {
                label->append(xml.text());
                if (label->size() > maxText) return fail("Knotentext zu lang.");
            }
        }
        return !xml.hasError() && depth == 0;
    }

    bool readNode(int parent, int level) {
        if (level > maxDepth || doc.count() >= maxNodes)
            return fail("Die Map überschreitet das Limit von 20.000 Knoten oder 192 Ebenen.");
        const int index = doc.count();
        const auto attr = xml.attributes();
        Node node;
        node.text = attr.value("TEXT").toString();
        if (node.text.size() > maxText) return fail("Knotentext zu lang.");
        node.id = attr.value("ID").toString();
        node.link = attr.value("LINK").toString();
        node.folded = attr.value("FOLDED") == u"true";
        node.parent = parent;
        if (parent >= 0) {
            node.left = parent == 0 ? attr.value("POSITION") == u"left" : doc.nodes[parent].left;
            doc.nodes[parent].children.push_back(index);
        }
        for (const auto& a : attr) {
            const auto key = a.name();
            if (key != u"TEXT" && key != u"ID" && key != u"POSITION" && key != u"FOLDED" &&
                key != u"CREATED" && key != u"MODIFIED" && key != u"LINK")
                doc.simplified = true;
        }
        if (attr.hasAttribute("ENCRYPTED_CONTENT") && node.text.isEmpty())
            node.text = QStringLiteral("[Verschlüsselter Knoten]");
        doc.nodes.push_back(std::move(node));
        while (!xml.atEnd()) {
            if (!next()) return false;
            if (xml.isEndElement()) return true;
            if (!xml.isStartElement()) continue;
            if (xml.name() == u"node") {
                if (!readNode(index, level + 1)) return false;
            } else if (xml.name() == u"icon") {
                auto& icons = doc.nodes[index].icons;
                if (icons.size() < 64) icons << xml.attributes().value("BUILTIN").toString();
                else doc.simplified = true;
                if (!extra()) return false;
            } else {
                doc.simplified = true;
                const bool label = xml.name() == u"richcontent" &&
                                   xml.attributes().value("TYPE") == u"NODE";
                QString text;
                if (!extra(label ? &text : nullptr)) return false;
                if (label && doc.nodes[index].text.isEmpty()) doc.nodes[index].text = text.trimmed();
            }
        }
        return false;
    }

    bool read() {
        bool mapSeen = false;
        while (!xml.atEnd()) {
            if (!next()) return false;
            if (!xml.isStartElement()) continue;
            if (!mapSeen) {
                if (xml.name() != u"map") return fail("Eine FreeMind-Map wurde erwartet.");
                doc.version = xml.attributes().value("version").toString();
                if (doc.version != "1.0.1")
                    return fail("Diese Vorschau unterstützt FreeMind 1.0.1. Die Datei bleibt unverändert.");
                mapSeen = true;
            } else if (xml.name() == u"node") {
                if (doc.count()) return fail("Die Map hat mehr als einen Wurzelknoten.");
                if (!readNode(-1, 1)) return false;
            } else {
                doc.simplified = true;
                if (!extra()) return false;
            }
        }
        if (xml.hasError()) return false;
        if (!doc.count()) return fail("Der Wurzelknoten fehlt.");
        return true;
    }

public:
    explicit Parser(const QByteArray& data) : xml(data) { xml.setEntityExpansionLimit(1024); }
    bool run(Document& out, QString& error) {
        if (!read()) {
            error = QString("Zeile %1, Spalte %2\n%3")
                .arg(xml.lineNumber()).arg(xml.columnNumber()).arg(xml.errorString());
            return false;
        }
        out = std::move(doc);
        error.clear();
        return true;
    }
};
} // namespace

bool parseMap(const QByteArray& data, Document& out, QString& error) {
    if (data.size() > maxBytes) {
        error = "Die Datei ist größer als 16 MiB.";
        return false;
    }
    return Parser(data).run(out, error);
}

bool loadMap(const QString& path, Document& out, QString& error) {
    QFile file(path);
    if (!QFileInfo(path).isFile()) {
        error = "Keine lokale Datei gefunden.";
        return false;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        error = file.errorString();
        return false;
    }
    const auto data = file.read(maxBytes + 1);
    if (file.error() != QFileDevice::NoError) {
        error = file.errorString();
        return false;
    }
    return parseMap(data, out, error);
}
} // namespace mapamora
