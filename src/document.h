#pragma once
#include <QByteArray>
#include <QStringList>
#include <QHash>
#include <vector>

namespace mapamora {
struct Arrow {
    QString destination, id, color;
    bool startHead = false, endHead = true;
    qsizetype start = 0, end = 0;
};

struct Node {
    QString text, id, link;
    QString foreground, background, fontName;
    int fontSize=0;
    bool bold=false,italic=false;
    qsizetype fontStart=0,fontEnd=0;
    QStringList icons;
    std::vector<std::pair<qsizetype,qsizetype>> iconRanges;
    int parent = -1;
    std::vector<int> children;
    std::vector<Arrow> arrows;
    bool left = false, folded = false, encrypted = false, rich = false;
    bool editable() const { return !encrypted && !rich; }
    qsizetype start = 0, openEnd = 0, closeStart = 0, end = 0;
    bool emptyTag() const { return openEnd == end; }
    int after = 0; // preorder index immediately following the entire subtree
};

enum class Style { Bold, Italic, Foreground, Background, Reset };
enum class Placement { Child, After, Before };

struct Document {
    QString version;
    QByteArray xml;
    std::vector<Node> nodes;
    QHash<QString,int> ids;
    bool simplified = false;
    int count() const { return static_cast<int>(nodes.size()); }
    QByteArray rename(int index,const QString& text) const;
    QByteArray setLink(int index,const QString& link) const;
    QByteArray insert(int index,Placement placement,const QString& text,int& created) const;
    QByteArray remove(int index) const;
    QByteArray connectNodes(const std::vector<int>& sources,int target) const;
    QByteArray removeArrow(int source,int number) const;
    QByteArray addIcon(const std::vector<int>& indices,const QString& id) const;
    QByteArray removeIcons(const std::vector<int>& indices,bool all) const;
    QByteArray linkTo(int source,int target) const;
    std::vector<int> matches(const QString& query) const;
    QByteArray format(const std::vector<int>& indices,Style property,const QString& value={}) const;
    QByteArray fold(int index) const; // -1 expands the entire tree
    static QByteArray blank();
    QByteArray move(int source,int target,Placement where,bool left,int& chosen) const;
    QByteArray fragment(const std::vector<int>& roots,QString* plain=nullptr) const;
    static QByteArray fromText(QString text);
    QByteArray paste(const Document& clip,int target,Placement where,bool left,int& chosen) const;
};

bool parseMap(const QByteArray& data, Document& out, QString& error);
bool loadMap(const QString& path, Document& out, QString& error);
// expected: observed previous file contents, null for a new file.
bool writeMap(const QString& path,const QByteArray& data,const QByteArray& expected,QString& error);
} // namespace mapamora
