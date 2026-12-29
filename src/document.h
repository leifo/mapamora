#pragma once

#include <QByteArray>
#include <QStringList>
#include <vector>

namespace mapamora {

// Index 0 is the root. FreeMind IDs are optional and are not tree indices.
struct Node {
    QString text;
    QString id;
    QString link;
    QStringList icons;
    int parent = -1;
    std::vector<int> children;
    bool left = false;
    bool folded = false;
};

struct Document {
    QString version;
    std::vector<Node> nodes;
    bool simplified = false;
    int count() const { return static_cast<int>(nodes.size()); }
};

// Transactional load: an error leaves the current document intact.
bool parseMap(const QByteArray& data, Document& out, QString& error);
bool loadMap(const QString& path, Document& out, QString& error);

} // namespace mapamora
