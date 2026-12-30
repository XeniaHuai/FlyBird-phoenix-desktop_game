#include "bird.h"
#include "gameconfig.h"

#include <QImage>
#include <QHash>
#include <QVector>
#include <QPainter>
#include <QRect>

namespace
{
// 整张图里所有不透明像素的外接矩形
QRect tightRect(const QImage& src)
{
    int minx = src.width(), miny = src.height(), maxx = -1, maxy = -1;
    for(int y=0;y<src.height();++y){
        const QRgb* line = reinterpret_cast<const QRgb*>(src.constScanLine(y));
        for(int x=0;x<src.width();++x){
            if(qAlpha(line[x]) > 24){
                if(x < minx) minx = x;
                if(x > maxx) maxx = x;
                if(y < miny) miny = y;
                if(y > maxy) maxy = y;
            }
        }
    }
    if(maxx < 0) return QRect(0,0,src.width(),src.height());
    return QRect(minx, miny, maxx-minx+1, maxy-miny+1);
}

// 素材包里的鸟图是“三帧竖排”的精灵图，这里切成三张一样大的图（居中补透明），
// 这样换帧时不会左右跳动
void loadBirdFrames(int theme, QPixmap out[3])
{
    static QHash<int, QVector<QPixmap>> cache;
    if(cache.contains(theme)){
        const QVector<QPixmap>& c = cache[theme];
        for(int i=0;i<3;i++) out[i] = c[i];
        return;
    }

    QImage sheet(Skin::birdPath(theme));
    QVector<QPixmap> frames;
    if(sheet.isNull()){
        QPixmap fallback(":/assets/images/bluebird-midflap.png");
        for(int i=0;i<3;i++) frames.append(fallback);
    }else{
        const int bandH = sheet.height() / 3;
        QImage parts[3];
        int cw = 0, ch = 0;
        for(int i=0;i<3;i++){
            QImage band = sheet.copy(0, i*bandH, sheet.width(), bandH);
            QRect r = tightRect(band);
            parts[i] = band.copy(r);
            cw = qMax(cw, parts[i].width());
            ch = qMax(ch, parts[i].height());
        }
        const int kBirdH = 31;                       // 场景里小鸟的统一高度
        const int kBirdW = qMax(1, ch > 0 ? cw * kBirdH / ch : kBirdH);
        for(int i=0;i<3;i++){
            QImage canvas(kBirdW, kBirdH, QImage::Format_ARGB32);
            canvas.fill(Qt::transparent);
            QImage scaled = parts[i].scaled(kBirdW, kBirdH, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            QPainter p(&canvas);
            p.drawImage((kBirdW - scaled.width())/2, (kBirdH - scaled.height())/2, scaled);
            p.end();
            frames.append(QPixmap::fromImage(canvas));
        }
    }
    cache.insert(theme, frames);
    for(int i=0;i<3;i++) out[i] = frames[i];
}
}

Bird::Bird(QGraphicsItem *parent)
    :QGraphicsPixmapItem(parent),m_vy(0),m_theme(-1),m_curFrame(-1)
{
    setZValue(1);                        // 小鸟画在管道上层
    setTheme(1);
    reset(300);
}

void Bird::setTheme(int theme)
{
    m_theme = Skin::clamp(theme);
    loadBirdFrames(m_theme, m_frames);
    for(int i = 0; i < 3; ++i) m_shapes[i] = alphaShape(m_frames[i]);
    m_curFrame = -1;
    applyFrame(1);                       // 默认平飞帧
}

QPainterPath Bird::alphaShape(const QPixmap& pm)
{
    QPainterPath path;
    if(pm.isNull()) return path;

    const QImage img = pm.toImage().convertToFormat(QImage::Format_ARGB32);
    for(int y=0;y<img.height();++y){
        const QRgb* line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
        int x = 0;
        while(x < img.width()){
            while(x < img.width() && qAlpha(line[x]) <= 24) ++x;
            if(x >= img.width()) break;
            const int start = x;
            while(x < img.width() && qAlpha(line[x]) > 24) ++x;
            path.addRect(QRectF(start, y, x - start, 1));
        }
    }
    return path;
}

QPainterPath Bird::shape() const
{
    if(m_curFrame >= 0 && m_curFrame < 3 && !m_shapes[m_curFrame].isEmpty())
        return m_shapes[m_curFrame];
    return QGraphicsPixmapItem::shape();
}

void Bird::applyFrame(int idx)
{
    if(idx < 0) idx = 0;
    if(idx > 2) idx = 2;
    if(idx == m_curFrame) return;
    m_curFrame = idx;
    setPixmap(m_frames[idx]);
}

void Bird::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    if(m_shieldGlow){
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        const QRectF r = boundingRect().adjusted(-5, -5, 5, 5);
        painter->setPen(QPen(QColor(110, 220, 255, 210), 2.5));
        painter->setBrush(QColor(90, 200, 255, 42));
        painter->drawEllipse(r);
        painter->restore();
    }
    QGraphicsPixmapItem::paint(painter, option, widget);
}

void Bird::reset(qreal startY)
{
    m_vy = 0;
    setPos(100, startY);
    setRotation(0);
    setOpacity(1.0);
    m_shieldGlow = false;
    m_curFrame = -1;
    applyFrame(1);
}

void Bird::flap(qreal lift)
{
    m_vy = lift;
    applyFrame(0);
}

void Bird::updatePhysic(qreal gravity)
{
    m_vy += gravity;                     // 重力加速
    setPos(x(), y() + m_vy);
    clampBoundary();
    setRotation(0);                      // 始终保持水平，不随升降俯仰

    // 简单翅膀动画：上升用上扇图，下落用下扇图
    if(m_vy < 0)        applyFrame(0);
    else if(m_vy > 1.0) applyFrame(2);
    else                applyFrame(1);
}

void Bird::clampBoundary()
{
    if(y() < 0){
        setY(0);
        m_vy = 0;
    }
    const qreal maxY = 560;
    if(y() > maxY){
        setY(maxY);
        m_vy = 0;
    }
}