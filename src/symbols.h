#pragma once
#include <QColor>
#include <QIcon>

class QPainter;
namespace mapamora {
enum class Symbol { Brand, Folder, Fit, Plus, Minus, More, Lock, Tree, Link };
void drawSymbol(QPainter& painter, Symbol symbol, const QRectF& rect, QColor color);
QIcon symbolIcon(Symbol symbol);
} // namespace mapamora
