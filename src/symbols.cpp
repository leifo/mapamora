#include "symbols.h"

#include <QPainter>
#include <QPainterPath>

namespace mapamora {
void drawSymbol(QPainter& p, Symbol symbol, const QRectF& rect, QColor color) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(rect.topLeft());
    p.scale(rect.width()/24, rect.height()/24);
    p.setPen(QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    auto line = [&](int a, int b, int c, int d) { p.drawLine(a,b,c,d); };
    auto dot = [&](qreal x, qreal y, qreal radius) {
        p.drawEllipse(QPointF(x,y), radius, radius);
    };
    QPainterPath path;
    switch (symbol) {
    case Symbol::Brand:
    case Symbol::Tree: {
        const bool brand = symbol == Symbol::Brand;
        const QColor ink = brand ? QColor("#08796f") : color;
        p.setPen(QPen(ink, brand ? 2.3 : 1.8, Qt::SolidLine, Qt::RoundCap));
        path.moveTo(4,12); path.cubicTo(12,12,8,4,16,4);
        path.moveTo(4,12); path.cubicTo(12,12,8,20,16,20);
        path.moveTo(5,12); path.lineTo(20,12);
        p.drawPath(path);
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        dot(4,12,3.55); dot(16.5,20,2.85); dot(20.5,12,2.85);
        if (brand) p.setBrush(QColor("#e67c34"));
        dot(16.5,4,2.85);
        break;
    }
    case Symbol::Folder:
        path.moveTo(2.5,18.5); path.lineTo(2.5,5); path.quadTo(2.5,4,4,4);
        path.lineTo(9,4); path.lineTo(11.5,7); path.lineTo(19,7);
        path.quadTo(20.5,7,20.5,8.5); path.lineTo(20.5,10);
        path.moveTo(2.5,19); path.lineTo(5.5,10.5); path.lineTo(22,10.5);
        path.lineTo(19.3,19); path.closeSubpath(); p.drawPath(path);
        break;
    case Symbol::Save:
        path.moveTo(3,3); path.lineTo(17,3); path.lineTo(21,7); path.lineTo(21,21);
        path.lineTo(3,21); path.closeSubpath(); p.drawPath(path);
        p.drawRect(QRectF(8,3,7,6)); p.drawRect(QRectF(7,14,10,7)); break;
    case Symbol::Arrow:
        dot(4,17,2.4); path.moveTo(6,16); path.cubicTo(13,16,10,7,21,7); p.drawPath(path);
        line(17,3,21,7); line(17,11,21,7); break;
    case Symbol::Find: dot(10,10,6.6); line(15,15,21,21); break;
    case Symbol::Edit:
        path.moveTo(3,21); path.lineTo(4,15); path.lineTo(16,3); path.lineTo(21,8);
        path.lineTo(9,20); path.closeSubpath(); p.drawPath(path); line(13,6,18,11); break;
    case Symbol::Plus: line(12,5,12,19); [[fallthrough]];
    case Symbol::Minus: line(5,12,19,12); break;
    case Symbol::Fit:
        for (int i=0; i<4; ++i) {
            line(3,8,3,3); line(3,3,8,3); p.translate(24,0); p.rotate(90);
        }
        p.drawRoundedRect(QRectF(7,8,10,8),1,1);
        break;
    case Symbol::More:
        p.setBrush(color); p.setPen(Qt::NoPen);
        for (int y : {5,12,19}) dot(12,y,1.8);
        break;
    case Symbol::Lock:
        p.drawRoundedRect(QRectF(5.5,10,13,11),2,2);
        path.moveTo(8,10); path.lineTo(8,7); path.arcTo(8,3,8,8,180,-180);
        path.lineTo(16,10); p.drawPath(path); line(12,14,12,17);
        break;
    case Symbol::Link:
        p.translate(12,12); p.rotate(-45); p.translate(-12,-12);
        path.moveTo(10,8); path.lineTo(6,8); path.arcTo(2,8,8,8,90,180); path.lineTo(10,16);
        path.moveTo(14,8); path.lineTo(18,8); path.arcTo(14,8,8,8,90,-180); path.lineTo(14,16);
        p.drawPath(path); line(8,12,16,12);
        break;
    }
    p.restore();
}

QIcon symbolIcon(Symbol symbol) {
    QIcon result;
    for (int size : {16,18,20,22,24,28,32,36,40,44,48,56,64,96,128,256}) {
        QPixmap pix(size,size);
        pix.fill(Qt::transparent);
        QPainter p(&pix);
        drawSymbol(p,symbol,QRectF(0,0,size,size),QColor("#344654"));
        p.end();
        result.addPixmap(pix);
    }
    return result;
}
} // namespace mapamora
