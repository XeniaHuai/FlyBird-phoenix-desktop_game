#ifndef BIRD_H
#define BIRD_H

#include <QGraphicsPixmapItem>
#include <QPainterPath>
#include <QPixmap>

class Bird : public QGraphicsPixmapItem
{
public:
    explicit Bird(QGraphicsItem *parent = nullptr);

    void setTheme(int theme);            // 换皮肤：重新切三帧精灵图
    void reset(qreal startY=300);
    void flap(qreal lift);
    void updatePhysic(qreal gravity);
    void clampBoundary();
    qreal getVy()const{return m_vy;}
    void setVy(qreal v){m_vy = v;}

    QPainterPath shape() const override; // 去掉贴图透明边缘的精确碰撞轮廓
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget = nullptr) override;

    void setShieldGlow(bool on) { m_shieldGlow = on; update(); }
    qreal collectRadius() const { return 13; }

private:
    void applyFrame(int idx);
    static QPainterPath alphaShape(const QPixmap& pm);

    qreal m_vy;
    int m_theme;
    int m_curFrame;
    QPixmap m_frames[3];                 // 上扇/平飞/下扇
    QPainterPath m_shapes[3];            // 三帧预先算好的不透明轮廓，切帧零扫描
    bool m_shieldGlow = false;           // 护盾生效时的蓝色光环
};

#endif // BIRD_H