#ifndef PICKUP_H
#define PICKUP_H

#include <QGraphicsItem>
#include <QPainterPath>
#include <QColor>

// 可收集物：金币、护盾、慢动作时钟。跟随管道同速左移，并自带旋转/浮动动画。
class Pickup : public QGraphicsItem
{
public:
    enum Type { COIN, SHIELD, SLOW };

    Pickup(Type type, qreal x, qreal y, QGraphicsItem *parent = nullptr);

    Type pickupType() const { return m_type; }
    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget = nullptr) override;

    void advanceStep(qreal speed, qreal dtMs);
    bool hits(const QPointF &birdCenter, qreal birdRadius) const;

private:
    Type m_type;
    qreal m_baseY;
    qreal m_phase;
    qreal m_radius;
    QColor m_color;
};

#endif // PICKUP_H
