#include "fx.h"

#include <QPainter>
#include <QFont>
#include <QRandomGenerator>
#include <QtMath>

FxItem::FxItem(QGraphicsItem *parent)
    : QGraphicsItem(parent)
{
    setZValue(9);
    setFlag(QGraphicsItem::ItemHasNoContents, false);
}

QRectF FxItem::boundingRect() const
{
    return QRectF(0, 0, 400, 600);
}

void FxItem::clear()
{
    m_particles.clear();
    m_texts.clear();
    m_banner.life = 0;
    m_flash = 0;
    m_slowTint = false;
    update();
}

void FxItem::burst(qreal x, qreal y, const QColor &color, int count, bool star)
{
    QRandomGenerator *rng = QRandomGenerator::global();
    for(int i = 0; i < count; ++i){
        const qreal ang = (2.0 * M_PI * i) / qMax(1, count)
                        + rng->bounded(-25, 25) / 100.0;
        const qreal spd = rng->bounded(9, 34) / 10.0;
        Particle p;
        p.x = x; p.y = y;
        p.vx = qCos(ang) * spd;
        p.vy = qSin(ang) * spd - 0.6;
        p.maxLife = rng->bounded(420, 820);
        p.life = p.maxLife;
        p.size = rng->bounded(25, 60) / 10.0;
        p.spin = rng->bounded(-8, 8);
        p.color = color;
        p.star = star;
        m_particles.append(p);
    }
    if(m_particles.size() > 180) m_particles.erase(m_particles.begin(),
                                                   m_particles.begin() + m_particles.size() - 180);
}

void FxItem::floatText(qreal x, qreal y, const QString &text,
                       const QColor &color, int pointSize)
{
    FloatText t;
    t.x = x; t.y = y; t.vy = -0.75;
    t.life = t.maxLife = 900;
    t.text = text;
    t.color = color;
    t.pointSize = pointSize;
    m_texts.append(t);
    if(m_texts.size() > 16) m_texts.removeFirst();
}

void FxItem::banner(const QString &title, const QString &sub, const QColor &color)
{
    m_banner.title = title;
    m_banner.sub = sub;
    m_banner.color = color;
    m_banner.maxLife = 1900;
    m_banner.life = m_banner.maxLife;
}

void FxItem::flash(qreal alpha)
{
    m_flash = qMax(m_flash, alpha);
}

void FxItem::step(qreal dtMs)
{
    const qreal dt = qBound<qreal>(0, dtMs, 60) / 16.6667;   // 以 60fps 为 1 个单位

    for(int i = m_particles.size() - 1; i >= 0; --i){
        Particle &p = m_particles[i];
        p.life -= dtMs;
        if(p.life <= 0){ m_particles.removeAt(i); continue; }
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.vy += 0.10 * dt;
        p.vx *= qPow(0.985, dt);
        p.spin += 0.12 * dt;
    }

    for(int i = m_texts.size() - 1; i >= 0; --i){
        FloatText &t = m_texts[i];
        t.life -= dtMs;
        if(t.life <= 0){ m_texts.removeAt(i); continue; }
        t.y += t.vy * dt;
        t.vy *= qPow(0.99, dt);
    }

    if(m_banner.life > 0) m_banner.life -= dtMs;
    if(m_flash > 0)       m_flash = qMax<qreal>(0, m_flash - dtMs / 260.0);
    if(m_slowTint)        m_slowPulse += dtMs;
    if(!m_particles.isEmpty() || !m_texts.isEmpty() || m_banner.life > 0
       || m_flash > 0 || m_slowTint)
        update();
}

void FxItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    // 慢动作时四周泛起淡蓝光晕，玩家一眼知道进入了减速状态
    if(m_slowTint){
        const qreal a = 0.16 + 0.08 * qSin(m_slowPulse / 180.0);
        QLinearGradient g(QPointF(0, 0), QPointF(0, 600));
        g.setColorAt(0, QColor(80, 190, 255, static_cast<int>(a * 255)));
        g.setColorAt(0.15, QColor(80, 190, 255, 0));
        g.setColorAt(0.85, QColor(80, 190, 255, 0));
        g.setColorAt(1, QColor(80, 190, 255, static_cast<int>(a * 255)));
        painter->fillRect(boundingRect(), g);
        QPen pen(QColor(120, 220, 255, static_cast<int>(a * 420)), 5);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        painter->drawRoundedRect(3, 3, 394, 594, 10, 10);
    }

    // 粒子
    for(const Particle &p : m_particles){
        const qreal k = qBound<qreal>(0, p.life / p.maxLife, 1);
        QColor c = p.color;
        c.setAlphaF(k);
        painter->setPen(Qt::NoPen);
        painter->setBrush(c);
        painter->save();
        painter->translate(p.x, p.y);
        painter->rotate(p.spin * 180.0 / M_PI);
        if(p.star){
            QPolygonF poly;
            for(int i = 0; i < 8; ++i){
                const qreal ang = i * M_PI / 4.0;
                const qreal r = (i % 2 == 0) ? p.size : p.size * 0.42;
                poly << QPointF(qCos(ang) * r, qSin(ang) * r);
            }
            painter->drawPolygon(poly);
        }else{
            painter->drawEllipse(QPointF(0, 0), p.size * 0.65, p.size * 0.42);
        }
        painter->restore();
    }

    // 飘字：白色描边 + 彩色填充，浅色天空也看得清
    for(const FloatText &t : m_texts){
        const qreal k = qBound<qreal>(0, t.life / t.maxLife, 1);
        QFont f;
        f.setPointSize(t.pointSize);
        f.setBold(true);
        painter->setFont(f);
        QColor c = t.color;
        c.setAlphaF(qMin<qreal>(1, k * 1.6));
        QPen outline(QColor(20, 26, 34, static_cast<int>(k * 190)), 3);
        painter->setPen(outline);
        painter->drawText(QPointF(t.x + 1, t.y + 1), t.text);
        painter->setPen(c);
        painter->drawText(QPointF(t.x, t.y), t.text);
    }

    // 成就 / 新纪录横幅
    if(m_banner.life > 0){
        const qreal k = qBound<qreal>(0, m_banner.life / m_banner.maxLife, 1);
        const qreal fade = qMin<qreal>(1.0, qMin(k * 4.0, (1.0 - k) * 8.0 + 0.25));
        const qreal y = 72 + (1.0 - fade) * -12;
        painter->setOpacity(fade);
        painter->setPen(QPen(m_banner.color, 2));
        painter->setBrush(QColor(14, 20, 30, 210));
        painter->drawRoundedRect(50, y, 300, 52, 14, 14);
        QFont ft; ft.setPointSize(15); ft.setBold(true);
        painter->setFont(ft);
        painter->setPen(m_banner.color);
        painter->drawText(QRectF(50, y + 4, 300, 26), Qt::AlignCenter, m_banner.title);
        QFont fs; fs.setPointSize(10);
        painter->setFont(fs);
        painter->setPen(QColor(235, 240, 245));
        painter->drawText(QRectF(50, y + 28, 300, 20), Qt::AlignCenter, m_banner.sub);
        painter->setOpacity(1.0);
    }

    // 撞击闪白
    if(m_flash > 0){
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(255, 255, 255, static_cast<int>(qBound<qreal>(0, m_flash, 1) * 200)));
        painter->drawRect(boundingRect());
    }

    painter->restore();
}
