#include "pickup.h"

#include <QPainter>
#include <QtMath>

Pickup::Pickup(Type type, qreal x, qreal y, QGraphicsItem *parent)
    : QGraphicsItem(parent), m_type(type), m_baseY(y), m_phase(0), m_radius(12)
{
    setPos(x, y);
    setZValue(2);       // 在管道(0)、小鸟(1)之上，特效层(9)之下
    m_color = (type == COIN)   ? QColor(255, 205, 40)
            : (type == SHIELD) ? QColor(70, 190, 255)
                               : QColor(190, 120, 255);
}

QRectF Pickup::boundingRect() const
{
    return QRectF(-16, -18, 32, 36);
}

QPainterPath Pickup::shape() const
{
    QPainterPath p;
    p.addEllipse(QPointF(0, 0), m_radius, m_radius);
    return p;
}

void Pickup::advanceStep(qreal speed, qreal dtMs)
{
    setX(x() - speed);
    m_phase += dtMs * (m_type == COIN ? 0.009 : 0.005);
    setY(m_baseY + qSin(m_phase) * 3.5);
}

bool Pickup::hits(const QPointF &birdCenter, qreal birdRadius) const
{
    const QPointF c = scenePos();
    const qreal dx = c.x() - birdCenter.x();
    const qreal dy = c.y() - birdCenter.y();
    const qreal r = m_radius + birdRadius;
    return dx * dx + dy * dy <= r * r;
}

void Pickup::paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    // 外发光
    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(m_color.red(), m_color.green(), m_color.blue(), 55));
    painter->drawEllipse(QPointF(0, 0), 15, 15);

    if(m_type == COIN){
        // 水平缩放模拟金币翻转，视觉上比静止圆片生动得多
        const qreal sx = qMax<qreal>(0.22, qAbs(qCos(m_phase)));
        painter->scale(sx, 1.0);
        QRadialGradient g(QPointF(-4, -5), 15);
        g.setColorAt(0, QColor(255, 246, 175));
        g.setColorAt(0.55, QColor(255, 200, 40));
        g.setColorAt(1, QColor(205, 130, 10));
        painter->setPen(QPen(QColor(150, 90, 0), 1.6));
        painter->setBrush(g);
        painter->drawEllipse(QPointF(0, 0), 11, 11);
        painter->setPen(QPen(QColor(255, 235, 140, 210), 1.2));
        painter->setBrush(Qt::NoBrush);
        painter->drawEllipse(QPointF(0, 0), 7.5, 7.5);
        painter->setPen(QColor(160, 95, 5));
        QFont f; f.setPointSize(10); f.setBold(true);
        painter->setFont(f);
        painter->drawText(QRectF(-7, -8, 14, 16), Qt::AlignCenter, "★");
    }else if(m_type == SHIELD){
        QPolygonF shield;
        shield << QPointF(0, -13) << QPointF(11, -8) << QPointF(10, 3)
               << QPointF(0, 13) << QPointF(-10, 3) << QPointF(-11, -8);
        QLinearGradient g(QPointF(0, -13), QPointF(0, 13));
        g.setColorAt(0, QColor(190, 240, 255));
        g.setColorAt(1, QColor(40, 140, 235));
        painter->setPen(QPen(QColor(255, 255, 255, 220), 1.8));
        painter->setBrush(g);
        painter->drawPolygon(shield);
        painter->setPen(QPen(Qt::white, 2.2));
        painter->drawLine(QPointF(0, -7), QPointF(0, 6));
        painter->drawLine(QPointF(-5, -1), QPointF(5, -1));
    }else{
        // 慢动作：紫色时钟 + 旋转指针
        QRadialGradient g(QPointF(-4, -4), 14);
        g.setColorAt(0, QColor(245, 225, 255));
        g.setColorAt(1, QColor(140, 75, 220));
        painter->setPen(QPen(QColor(255, 255, 255, 220), 1.8));
        painter->setBrush(g);
        painter->drawEllipse(QPointF(0, 0), 11, 11);
        painter->setPen(QPen(QColor(80, 35, 140), 2));
        painter->drawLine(QPointF(0, 0), QPointF(qCos(m_phase) * 7, qSin(m_phase) * 7));
        painter->drawLine(QPointF(0, 0), QPointF(0, -5));
    }

    painter->restore();
}
