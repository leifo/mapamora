#include "document.h"

#include <QFile>
#include <QFileInfo>
#include <QXmlStreamReader>
#include <QSaveFile>
#include <QDateTime>
#include <QRandomGenerator>
#include <QSet>
#include <algorithm>

namespace mapamora {
namespace {
constexpr qint64 maxBytes = 16 * 1024 * 1024;
constexpr int maxNodes = 20000;
constexpr int maxDepth = 192;
constexpr int maxText = 65536;

class Parser {
    QXmlStreamReader xml;
    Document doc;
    qsizetype start=0, end=0;
    bool empty=false;

    // Follow the validated token stream, retaining byte offsets in the original
    // file. QXmlStreamReader character offsets are not raw UTF-8 byte offsets.
    bool locate() {
        const auto& data = doc.xml;
        if (xml.isEndElement() && empty) {
            empty=false;
            start=end;
            return true;
        }
        while ((start=data.indexOf('<',end))>=0) {
            const QByteArrayView rest(data.constData()+start,data.size()-start);
            const char* stop = rest.startsWith("<!--") ? "-->" :
                               rest.startsWith("<![CDATA[") ? "]]>" :
                               rest.startsWith("<?") ? "?>" : nullptr;
            if (stop) {
                const auto p = data.indexOf(stop,start+2);
                if (p<0) break;
                end = p + qstrlen(stop);
                continue;
            }
            if (rest.startsWith("</") != xml.isEndElement()) break;
            char quote=0;
            for (end=start+1;end<data.size();++end) {
                const char c=data.at(end);
                if (quote) { if (c==quote) quote=0; }
                else if (c=='"' || c=='\'') quote=c;
                else if (c=='>') {
                    empty=data.at(end-1)=='/';
                    ++end;
                    return true;
                }
            }
            break;
        }
        return fail("XML-Position konnte nicht sicher bestimmt werden.");
    }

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
        if (xml.isStartElement() || xml.isEndElement()) return locate();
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
        node.start=start;
        node.openEnd=end;
        node.text = attr.value("TEXT").toString();
        if (node.text.size() > maxText) return fail("Knotentext zu lang.");
        node.id = attr.value("ID").toString();
        if (!node.id.isEmpty()) {
            if (doc.ids.contains(node.id)) return fail("Doppelte Knoten-ID.");
            doc.ids.insert(node.id,index);
        }
        node.link = attr.value("LINK").toString();
        node.foreground=attr.value("COLOR").toString();
        node.background=attr.value("BACKGROUND_COLOR").toString();
        node.folded = attr.value("FOLDED") == u"true";
        node.parent = parent;
        if (parent >= 0) {
            node.left = parent == 0 ? attr.value("POSITION") == u"left" : doc.nodes[parent].left;
            doc.nodes[parent].children.push_back(index);
        }
        for (const auto& a : attr) {
            const auto key = a.name();
            if (key != u"TEXT" && key != u"ID" && key != u"POSITION" && key != u"FOLDED" &&
                key != u"CREATED" && key != u"MODIFIED" && key != u"LINK" &&
                key != u"COLOR" && key != u"BACKGROUND_COLOR")
                doc.simplified = true;
        }
        node.encrypted=attr.hasAttribute("ENCRYPTED_CONTENT");
        if (node.encrypted && node.text.isEmpty())
            node.text = QStringLiteral("[Verschlüsselter Knoten]");
        doc.nodes.push_back(std::move(node));
        while (!xml.atEnd()) {
            if (!next()) return false;
            if (xml.isEndElement()) {
                auto& n=doc.nodes[index];
                n.closeStart=start;
                n.end=end;
                n.after=doc.count();
                return true;
            }
            if (!xml.isStartElement()) continue;
            if (xml.name() == u"node") {
                if (!readNode(index, level + 1)) return false;
            } else if (xml.name() == u"arrowlink") {
                Arrow arrow;
                const auto a=xml.attributes();
                arrow.destination=a.value("DESTINATION").toString();
                arrow.id=a.value("ID").toString();
                arrow.color=a.value("COLOR").toString();
                arrow.startHead=a.value("STARTARROW")==u"Default";
                arrow.endHead=a.value("ENDARROW")!=u"None";
                arrow.start=start;
                if (!extra()) return false;
                arrow.end=end;
                doc.nodes[index].arrows.push_back(std::move(arrow));
            } else if (xml.name() == u"font") {
                auto& n=doc.nodes[index];
                n.fontStart=start;
                n.fontEnd=end;
                const auto a=xml.attributes();
                n.bold=a.value("BOLD")==u"true";
                n.italic=a.value("ITALIC")==u"true";
                n.fontName=a.value("NAME").toString();
                n.fontSize=a.value("SIZE").toInt();
                if (!extra()) return false;
            } else if (xml.name() == u"icon") {
                const auto begin=start;
                auto& icons = doc.nodes[index].icons;
                if (icons.size() < 64) icons << xml.attributes().value("BUILTIN").toString();
                else doc.simplified = true;
                if (!extra()) return false;
                doc.nodes[index].iconRanges.emplace_back(begin,end);
            } else {
                doc.simplified = true;
                const bool label = xml.name() == u"richcontent" &&
                                   xml.attributes().value("TYPE") != u"NOTE";
                if (label) doc.nodes[index].rich=true;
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
                    return fail("Mapamora unterstützt FreeMind 1.0.1. Die Datei bleibt unverändert.");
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
    explicit Parser(const QByteArray& data) : xml(data) { doc.xml=data; xml.setEntityExpansionLimit(1024); }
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
    if (data.contains(char(0))) {
        error="Die Datei benötigt eine ASCII-kompatible XML-Kodierung.";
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

namespace {
QByteArray escaped(const QString& text) {
    QByteArray value;
    for (const char32_t c : text.toUcs4()) {
        switch (c) {
        case '&': value+="&amp;"; break;
        case '<': value+="&lt;"; break;
        case '>': value+="&gt;"; break;
        case '"': value+="&quot;"; break;
        case '\'': value+="&apos;"; break;
        default:
            // FreeMind 1.0.1 resolves numeric entities via a Java char.
            // Supplementary characters must travel as literal UTF-8.
            if (c>0xffff) value+=QString::fromUcs4(&c,1).toUtf8();
            else if (c<32 || c>126) value+="&#x"+QByteArray::number(uint(c),16)+";";
            else value+=char(c);
        }
    }
    return value;
}
QByteArray stamp() { return QByteArray::number(QDateTime::currentMSecsSinceEpoch()); }
QByteArray newId(const QByteArray& prefix,const QByteArray& existing) {
    QByteArray id;
    do id=prefix+QByteArray::number(QRandomGenerator::global()->bounded(1,2000000000));
    while (existing.contains(id));
    return id;
}
QByteArray newNode(const QString& text,const QByteArray& xml,const QByteArray& side={}) {
    const auto now=stamp();
    return "<node CREATED=\""+now+"\" ID=\""+newId("ID_",xml)+"\" MODIFIED=\""+now+"\""+
           (side.isEmpty()?QByteArray():" POSITION=\""+side+"\"")+" TEXT=\""+escaped(text)+"\"/>";
}

// Modify just the relevant bytes in one validated start tag. A null value
// removes the attribute. Whitespace, unknown attributes and quoting survive.
void attr(QByteArray& tag,const QByteArray& name,const QByteArray& value) {
    auto space=[](char c){ return c==' ' || c=='\n' || c=='\r' || c=='\t'; };
    qsizetype i=1;
    while (i<tag.size() && !space(tag[i]) && tag[i]!='/' && tag[i]!='>') ++i;
    qsizetype at=-1;
    while (i<tag.size()) {
        const auto start=i;
        while (i<tag.size() && space(tag[i])) ++i;
        if (i>=tag.size() || tag[i]=='/' || tag[i]=='>') {
            if (at<0) at=start;
            break;
        }
        const auto keyStart=i;
        while (i<tag.size() && tag[i]!='=' && !space(tag[i])) ++i;
        const auto key=tag.mid(keyStart,i-keyStart);
        while (i<tag.size() && tag[i]!='\'' && tag[i]!='"') ++i;
        if (i>=tag.size()) return;
        const auto left=i;
        i=tag.indexOf(tag[left],left+1);
        if (i<0) return;
        if (key==name) {
            if (value.isNull()) tag.remove(start,i+1-start);
            else tag.replace(left+1,i-left-1,value);
            return;
        }
        if (at<0 && key>name) at=start;
        ++i;
    }
    if (!value.isNull() && at>=0) tag.insert(at," "+name+"=\""+value+"\"");
}
struct Edit {
    qsizetype from,to;
    QByteArray data;
};
struct Changes {
    const Document& doc;
    QByteArray lf;
    std::vector<Edit> edits;
    explicit Changes(const Document& d):doc(d),lf(d.xml.contains("\r\n")?"\r\n":"\n") {}
    QByteArray tag(const Node& n) const { return doc.xml.mid(n.start,n.openEnd-n.start); }
    void change(const Node& n,QByteArray tag,bool update=true) {
        if (update) attr(tag,"MODIFIED",stamp());
        edits.push_back({n.start,n.openEnd,tag});
    }
    void add(const Node& n,QByteArray tag,const QByteArray& body,bool first) {
        attr(tag,"MODIFIED",stamp());
        if (n.emptyTag()) {
            tag.chop(2);
            edits.push_back({n.start,n.openEnd,tag+">"+lf+body+lf+"</node>"});
        } else {
            change(n,tag,false);
            if (first) edits.push_back({n.openEnd,n.openEnd,lf+body});
            else edits.push_back({n.closeStart,n.closeStart,body+lf});
        }
    }
    void erase(qsizetype from,qsizetype to) {
        if (QByteArrayView(doc.xml).sliced(to).startsWith(lf)) to+=lf.size();
        edits.push_back({from,to,{}});
    }
    QByteArray finish() {
        if (edits.empty()) return doc.xml;
        std::sort(edits.begin(),edits.end(),[](const Edit& a,const Edit& b){
            return a.from==b.from ? a.to<b.to : a.from<b.from;
        });
        QByteArray data;
        data.reserve(doc.xml.size()+256);
        qsizetype pos=0;
        for (const auto& e : edits) {
            if (e.from<pos || e.from>e.to || e.to>doc.xml.size()) return {};
            data.append(doc.xml.constData()+pos,e.from-pos);
            data+=e.data;
            pos=e.to;
        }
        data.append(doc.xml.constData()+pos,doc.xml.size()-pos);
        return data;
    }
};
} // namespace

QByteArray Document::blank() {
    return "<map version=\"1.0.1\">\n"+newNode("Neue Mindmap",{})+"\n</map>\n";
}
QByteArray Document::rename(int index,const QString& text) const {
    const auto& n=nodes.at(index);
    if (!n.editable() || text==n.text) return xml;
    Changes c(*this);
    auto tag=c.tag(n);
    attr(tag,"TEXT",text.isEmpty()?QByteArray(""):escaped(text));
    c.change(n,tag);
    return c.finish();
}
QByteArray Document::setLink(int index,const QString& link) const {
    const auto& n=nodes.at(index);
    if (n.encrypted || link==n.link) return xml;
    Changes c(*this);
    auto tag=c.tag(n);
    attr(tag,"LINK",link.isEmpty()?QByteArray():escaped(link));
    c.change(n,tag);
    return c.finish();
}
QByteArray Document::insert(int index,Placement placement,const QString& text,int& created) const {
    if (!index) placement=Placement::Child;
    const auto& n=nodes.at(index);
    const bool child=placement==Placement::Child;
    const int p=child?index:n.parent;
    const auto& parent=nodes.at(p);
    created=index;
    if (parent.encrypted) return xml;
    QByteArray side;
    if (p==0) {
        int balance=0;
        for (int i:parent.children) balance+=nodes[i].left?-1:1;
        side=(child?balance>0:n.left)?"left":"right";
    }
    const auto element=newNode(text,xml,side);
    Changes c(*this);
    auto tag=c.tag(parent);
    if (parent.folded) attr(tag,"FOLDED",{});
    created=n.after;
    if (child) c.add(parent,tag,element,false);
    else {
        c.change(parent,tag);
        if (placement==Placement::Before) {
            created=index;
            c.edits.push_back({n.start,n.start,element+c.lf});
        } else c.edits.push_back({n.end,n.end,c.lf+element});
    }
    return c.finish();
}
QByteArray Document::remove(int index) const {
    if (index<=0) return xml;
    const auto& n=nodes.at(index);
    QSet<QString> removed;
    for (int i=index;i<n.after;++i) if (!nodes[i].id.isEmpty()) removed.insert(nodes[i].id);
    Changes c(*this);
    c.erase(n.start,n.end);
    for (int i=0;i<count();++i) {
        if (i>=index && i<n.after) continue;
        const auto& other=nodes[i];
        bool update=(i==n.parent);
        const bool unlink=other.link.startsWith('#') && removed.contains(other.link.mid(1));
        for (const auto& a:other.arrows) if (removed.contains(a.destination)) {
            c.erase(a.start,a.end);
            update=true;
        }
        if (update || unlink) {
            auto tag=c.tag(other);
            if (unlink) attr(tag,"LINK",{});
            if (i==n.parent && other.children.size()==1) attr(tag,"FOLDED",{});
            c.change(other,tag);
        }
    }
    return c.finish();
}
QByteArray Document::connectNodes(const std::vector<int>& sources,int target) const {
    const auto& to=nodes.at(target);
    Changes c(*this);
    auto dest=to.id.isEmpty()?newId("ID_",xml):escaped(to.id);
    QSet<int> seen;
    QSet<QByteArray> generated;
    for (int i:sources) {
        const auto& n=nodes.at(i);
        if (i==target || n.encrypted || seen.contains(i)) continue;
        seen.insert(i);
        if (!to.id.isEmpty() && std::any_of(n.arrows.begin(),n.arrows.end(),
            [&](const Arrow& a){return a.destination==to.id;})) continue;
        QByteArray id;
        do id=newId("Arrow_ID_",xml); while (generated.contains(id));
        generated.insert(id);
        const auto body="<arrowlink COLOR=\"#08796f\" DESTINATION=\""+dest+
            "\" ENDARROW=\"Default\" ENDINCLINATION=\"75;0;\" ID=\""+id+
            "\" STARTARROW=\"None\" STARTINCLINATION=\"75;0;\"/>";
        c.add(n,c.tag(n),body,true);
    }
    if (!c.edits.empty() && to.id.isEmpty()) {
        auto tag=c.tag(to);
        attr(tag,"ID",dest);
        c.change(to,tag);
    }
    return c.finish();
}
QByteArray Document::removeArrow(int source,int number) const {
    const auto& n=nodes.at(source);
    const auto& a=n.arrows.at(number);
    Changes c(*this);
    c.erase(a.start,a.end);
    c.change(n,c.tag(n));
    return c.finish();
}
QByteArray Document::fold(int index) const {
    Changes c(*this);
    for (int i=0;i<count();++i) {
        const auto& n=nodes[i];
        if (index<0?!n.folded:(i!=index || n.children.empty())) continue;
        auto tag=c.tag(n);
        attr(tag,"FOLDED",n.folded?QByteArray():QByteArray("true"));
        c.change(n,tag,false);
    }
    return c.finish();
}

namespace {
QByteArray inject(Changes& c,int target,Placement where,const QByteArray& portion,
                  int& chosen,int source=-1) {
    const auto& d=c.doc;
    const auto& t=d.nodes.at(target);
    int parent=where==Placement::Child?target:t.parent;
    if (parent<0 || d.nodes[parent].encrypted || portion.isEmpty()) return d.xml;
    const auto& p=d.nodes[parent];
    auto tag=c.tag(p);
    if (p.folded) attr(tag,"FOLDED",{});
    chosen=where==Placement::Before?target:t.after;
    if (source>0) {
        const auto& s=d.nodes[source];
        if (target>=source && target<s.after) return d.xml;
        if (chosen>=s.after) chosen-=s.after-source;
        c.erase(s.start,s.end);
        if (s.parent!=parent) {
            const auto& old=d.nodes[s.parent];
            auto oldTag=c.tag(old);
            if (old.children.size()==1) attr(oldTag,"FOLDED",{});
            c.change(old,oldTag);
        }
    }
    if (where==Placement::Child) c.add(p,tag,portion,false);
    else {
        c.change(p,tag);
        if (where==Placement::Before) c.edits.push_back({t.start,t.start,portion+c.lf});
        else c.edits.push_back({t.end,t.end,c.lf+portion});
    }
    return c.finish();
}
QByteArray position(const Node& target,Placement where,bool left) {
    if (where==Placement::Child) {
        if (target.parent<0) return left?"left":"right";
    } else if (target.parent==0) return target.left?"left":"right";
    return {};
}
} // namespace

QByteArray Document::move(int source,int target,Placement where,bool left,int& chosen) const {
    chosen=source;
    if (source<=0 || source>=count() || target<0 || target>=count()) return xml;
    const auto& s=nodes[source];
    if (target>=source && target<s.after) return xml;
    if ((where==Placement::Before && target==s.after && s.parent==nodes[target].parent && s.left==nodes[target].left)
     || (where==Placement::After && nodes[target].after==source && s.parent==nodes[target].parent && s.left==nodes[target].left)
     || (where==Placement::Child && target==s.parent && nodes[target].children.back()==source && (target!=0 || s.left==left))) return xml;
    Changes c(*this);
    auto tag=c.tag(s);
    attr(tag,"POSITION",position(nodes[target],where,left));
    return inject(c,target,where,tag+xml.mid(s.openEnd,s.end-s.openEnd),chosen,source);
}

// A private wrapper allows several disjoint subtrees in one clipboard item.
// A second, plain-text representation works with other applications.
QByteArray Document::fragment(const std::vector<int>& roots,QString* plain) const {
    QByteArray body="<map version=\"1.0.1\"><node>";
    for (const int index:roots) {
        const auto& n=nodes.at(index);
        body+=xml.mid(n.start,n.end-n.start);
        if (plain) {
            for (int i=index;i<n.after;++i) {
                int depth=0;
                for (int a=i;a!=index;a=nodes[a].parent) ++depth;
                if (i!=roots.front()) *plain+='\n';
                *plain+=QString(depth,'\t')+nodes[i].text;
            }
        }
    }
    return body+"</node></map>";
}

QByteArray Document::fromText(QString text) {
    text.replace("\r\n","\n").replace('\r','\n');
    if (text.isEmpty() || text.size()>maxBytes) return {};
    QByteArray out="<map version=\"1.0.1\"><node>";
    std::vector<int> levels;
    int total=0;
    for (const auto& line:text.split('\n')) {
        int tabs=0;
        while (tabs<line.size() && line[tabs]=='\t') ++tabs;
        if (tabs==line.size()) continue;
        if (++total>maxNodes || tabs>maxDepth) return {};
        while (!levels.empty() && levels.back()>=tabs) {
            levels.pop_back();
            out+="</node>";
        }
        levels.push_back(tabs);
        out+="<node TEXT=\""+escaped(line.mid(tabs))+"\">";
        if (out.size()>maxBytes) return {};
    }
    for (size_t i=0;i<levels.size();++i) out+="</node>";
    return out+"</node></map>";
}

QByteArray Document::paste(const Document& clip,int target,Placement where,bool left,int& chosen) const {
    chosen=target;
    if (clip.count()<2 || target<0 || target>=count()) return xml;
    if (clip.count()-1+count()>maxNodes) return {};
    // Remap node IDs, arrow IDs, and internal references as one operation.
    // Forward links also work when their destination comes later in the fragment.
    Changes copy(clip);
    QHash<QString,QByteArray> remap;
    QSet<QByteArray> used;
    auto fresh=[&](const QByteArray& prefix) {
        QByteArray key;
        do key=prefix+QByteArray::number(QRandomGenerator::global()->bounded(1,2000000000));
        while (used.contains(key) || ids.contains(QString::fromLatin1(key)));
        used.insert(key);
        return key;
    };
    for (const auto& n:nodes)
        for (const auto& a:n.arrows) used.insert(a.id.toUtf8());
    for (int i=1;i<clip.count();++i) {
        const auto& id=clip.nodes[i].id;
        if (!id.isEmpty()) remap.insert(id,fresh("ID_"));
    }
    const auto now=stamp();
    for (int i=1;i<clip.count();++i) {
        const auto& n=clip.nodes[i];
        auto tag=copy.tag(n);
        attr(tag,"ID",n.id.isEmpty()?fresh("ID_"):remap.value(n.id));
        attr(tag,"CREATED",now);
        attr(tag,"MODIFIED",now);
        if (n.parent==0) attr(tag,"POSITION",position(nodes[target],where,left));
        if (n.link.startsWith('#')) {
            const auto id=n.link.mid(1);
            if (remap.contains(id)) attr(tag,"LINK","#"+remap.value(id));
            else if (!ids.contains(id)) attr(tag,"LINK",{});
        }
        copy.change(n,tag,false);
        for (const auto& a:n.arrows) {
            if (!remap.contains(a.destination) && !ids.contains(a.destination)) {
                copy.erase(a.start,a.end);
                continue;
            }
            auto arrow=clip.xml.mid(a.start,a.end-a.start);
            if (remap.contains(a.destination)) attr(arrow,"DESTINATION",remap.value(a.destination));
            attr(arrow,"ID",fresh("Arrow_ID_"));
            copy.edits.push_back({a.start,a.end,arrow});
        }
    }
    Document clean;
    QString error;
    if (!parseMap(copy.finish(),clean,error)) return {};
    Changes c(*this);
    QByteArray elements;
    for (int i:clean.nodes[0].children) {
        const auto& n=clean.nodes[i];
        if (!elements.isEmpty()) elements+=c.lf;
        elements+=clean.xml.mid(n.start,n.end-n.start);
    }
    return inject(c,target,where,elements,chosen);
}

QByteArray Document::addIcon(const std::vector<int>& indices,const QString& id) const {
    Changes c(*this);
    for (int i:indices) {
        const auto& n=nodes.at(i);
        if (n.encrypted || n.icons.size()>=64) continue;
        const auto icon="<icon BUILTIN=\""+escaped(id)+"\"/>";
        if (n.iconRanges.empty()) c.add(n,c.tag(n),icon,true);
        else {
            const auto offset=n.iconRanges.back().second;
            c.change(n,c.tag(n));
            c.edits.push_back({offset,offset,c.lf+icon});
        }
    }
    return c.finish();
}
QByteArray Document::removeIcons(const std::vector<int>& indices,bool all) const {
    Changes c(*this);
    for (int i:indices) {
        const auto& n=nodes.at(i);
        if (n.encrypted || n.iconRanges.empty()) continue;
        c.change(n,c.tag(n));
        for (auto it=n.iconRanges.rbegin();it!=n.iconRanges.rend();++it) {
            c.erase(it->first,it->second);
            if (!all) break;
        }
    }
    return c.finish();
}
QByteArray Document::linkTo(int source,int target) const {
    if (source==target || nodes.at(source).encrypted) return xml;
    const auto& to=nodes.at(target);
    if (!to.id.isEmpty()) return setLink(source,"#"+to.id);
    const auto id=newId("ID_",xml);
    const auto& from=nodes.at(source);
    Changes c(*this);
    auto dest=c.tag(to),src=c.tag(from);
    attr(dest,"ID",id);
    attr(src,"LINK","#"+id);
    c.change(to,dest);
    c.change(from,src);
    return c.finish();
}
std::vector<int> Document::matches(const QString& query) const {
    std::vector<int> found;
    if (query.isEmpty()) return found;
    for (int i=0;i<count();++i) {
        const auto& n=nodes[i];
        if (n.text.contains(query,Qt::CaseInsensitive) || n.link.contains(query,Qt::CaseInsensitive))
            found.push_back(i);
    }
    return found;
}

QByteArray Document::format(const std::vector<int>& indices,Style property,const QString& value) const {
    Changes c(*this);
    for (int i:indices) {
        const auto& n=nodes.at(i);
        if (n.encrypted) continue;
        auto tag=c.tag(n);
        auto font=n.fontEnd?xml.mid(n.fontStart,n.fontEnd-n.fontStart):QByteArray();
        const auto oldFont=font;
        const bool reset=property==Style::Reset;
        const bool enabled=value=="true";
        if (property==Style::Foreground || reset)
            attr(tag,"COLOR",reset || value.isEmpty()?QByteArray():escaped(value));
        if (property==Style::Background || reset)
            attr(tag,"BACKGROUND_COLOR",reset || value.isEmpty()?QByteArray():escaped(value));
        if (font.isEmpty() && enabled && (property==Style::Bold || property==Style::Italic))
            font="<font NAME=\"SansSerif\" SIZE=\"12\"/>";
        if (!font.isEmpty()) {
            if (property==Style::Bold || reset) attr(font,"BOLD",!reset && enabled?QByteArray("true"):QByteArray());
            if (property==Style::Italic || reset) attr(font,"ITALIC",!reset && enabled?QByteArray("true"):QByteArray());
        }
        if (tag==c.tag(n) && font==oldFont) continue;
        if (font!=oldFont && oldFont.isEmpty()) c.add(n,tag,font,true);
        else {
            c.change(n,tag);
            if (font!=oldFont) c.edits.push_back({n.fontStart,n.fontEnd,font});
        }
    }
    return c.finish();
}

bool writeMap(const QString& path,const QByteArray& data,const QByteArray& expected,QString& error) {
    Document check;
    if (!parseMap(data,check,error)) return false;
    auto store=[&](const QString& file,const QByteArray& bytes) {
        QSaveFile out(file);
        out.setDirectWriteFallback(false);
        if (!out.open(QIODevice::WriteOnly) || out.write(bytes)!=bytes.size() || !out.commit()) {
            error=QFileInfo(file).fileName()+"\n"+out.errorString();
            return false;
        }
        return true;
    };
    auto unchanged=[&] {
        QFile f(path);
        if (expected.isNull()) return !f.exists() && !QFileInfo(path).isSymLink();
        return f.open(QIODevice::ReadOnly) && f.size()==expected.size() && f.readAll()==expected;
    };
    error="Die Datei wurde außerhalb von Mapamora geändert oder ist nicht mehr verfügbar. "
          "Bitte wähle „Speichern unter …“ und einen neuen Namen.";
    if (!unchanged()) return false;
    if (!expected.isNull()) {
        if (expected==data) { error.clear(); return true; }
        if (QFileInfo(path+".bak").isSymLink() || QFileInfo(path).isSymLink()) {
            error="Bei Dateiverknüpfungen bitte unter einem neuen Namen speichern.";
            return false;
        }
        if (!store(path+".bak",expected) || !unchanged()) return false;
    }
    if (!store(path,data)) return false;
    error.clear();
    return true;
}
} // namespace mapamora
