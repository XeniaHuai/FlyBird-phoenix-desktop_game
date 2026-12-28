#ifndef FX_H
#define FX_H

#include <QGraphicsItem>
#include <QColor>
#include <QList>
#include <QString>

// 全场景特效层：粒子、飘字、成就横幅、撞击闪白、慢动作蓝边。
// z 值放在游戏元素之上、按钮/面板之下，所有内容由 step(dt) 驱动，暂停时自然静止。
class FxItem : public QGraphicsItem
{
public:
    explicit FxItem(QGraphicsItem *parent = nullptr);

    QRectF boundingRect() const override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget = nullptr) override;

    void burst(qreal x, qreal y, const QColor &color, int count = 14, bool star = false);
    void floatText(qreal x, qreal y, const QString &text,
                   const QColor &color, int pointSize = 16);
    void banner(const QString &title, const QString &sub, const QColor &color);
    void flash(qreal alpha = 0.55);
    void setSlowTint(bool on) { m_slowTint = on; }
    void clear();
    void step(qreal dtMs);

private:
    struct Particle {
        qreal x, y, vx, vy, life, maxLife, size, spin;
        QColor color;
        bool star;
    };
    struct FloatText {
        qreal x, y, vy, life, maxLife;
        QString text;
        QColor color;
        int pointSize;
    };
    struct Banner {
        qreal life, maxLife;
        QString title, sub;
        QColor color;
    };

    QList<Particle> m_particles;
    QList<FloatText> m_texts;
    Banner m_banner;
    qreal m_flash = 0;
    qreal m_slowPulse = 0;
    bool m_slowTint = false;
};

#endif // FX_H
