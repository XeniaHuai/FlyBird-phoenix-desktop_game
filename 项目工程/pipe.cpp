#include "pipe.h"
#include "bird.h"
#include "gameconfig.h"

#include <QHash>
#include <QImage>
#include <QPainter>
#include <QRandomGenerator>

int PipePair::s_theme = -1;
namespace { QRandomGenerator* s_rng = nullptr; }

namespace
{
// 懒加载的贴图缓存：函数内静态量，保证第一次使用时已经存在 QGuiApplication
struct PipeSprites{
    QPixmap capBottom;      // 上管道底部的管口（管口朝下）
    QPixmap bodyBottom;     // 上管道的管身
    QPixmap capTop;         // 下管道顶部的管口（管口朝上）
    QPixmap bodyTop;        // 下管道的管身
};

QHash<int, PipeSprites>& spriteCache()
{
    static QHash<int, PipeSprites> cache;
    return cache;
}
}

namespace
{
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

// 某一行里有几个不透明像素
int rowWidth(const QImage& img, int y)
{
    const QRgb* line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
    int n = 0;
    for(int x=0;x<img.width();++x) if(qAlpha(line[x]) > 24) ++n;
    return n;
}

// 把一根管道切成“管口 + 管身”。
// capAtTop=true 表示管口在图上方（下管道），否则在下方（上管道）。
// 管口比管身宽一点点，用行宽突变来找分界。
void splitPipe(const QImage& img, bool capAtTop, QPixmap& cap, QPixmap& body)
{
    const QImage tight = img.copy(tightRect(img));
    int maxW = 0;
    for(int y=0;y<tight.height();++y) maxW = qMax(maxW, rowWidth(tight, y));

    int capRows = 0;
    if(capAtTop){
        for(int y=0;y<tight.height();++y){
            if(rowWidth(tight, y) > maxW*0.92) ++capRows;
            else break;
        }
    }else{
        for(int y=tight.height()-1;y>=0;--y){
            if(rowWidth(tight, y) > maxW*0.92) ++capRows;
            else break;
        }
    }

    // 至少留一半给管身，避免识别失败时整根都被当成管口
    if(capRows < 4 || capRows > tight.height()*0.6) capRows = tight.height()/4;

    if(capAtTop){
        cap = QPixmap::fromImage(tight.copy(0, 0, tight.width(), capRows));
        body = QPixmap::fromImage(tight.copy(0, capRows, tight.width(), tight.height()-capRows));
    }else{
        cap = QPixmap::fromImage(tight.copy(0, tight.height()-capRows, tight.width(), capRows));
        body = QPixmap::fromImage(tight.copy(0, 0, tight.width(), tight.height()-capRows));
    }
}
}

void PipePair::setGlobalTheme(int theme)
{
    s_theme = Skin::clamp(theme);   // 切片按主题缓存，切回来时直接命中
}

void PipePair::setRandomGenerator(QRandomGenerator* gen)
{
    s_rng = gen;                    // nullptr 表示使用 QRandomGenerator::global()
}

void PipePair::ensureSprites()
{
    const int theme = Skin::clamp(s_theme);
    QHash<int, PipeSprites>& cache = spriteCache();
    if(cache.contains(theme)) return;

    PipeSprites sp;
    QImage sheet(Skin::pipePath(theme));
    if(sheet.isNull()){
        // 兜底：老素材
        QPixmap old(":/assets/images/pipe-green.png");
        sp.capBottom = old; sp.bodyBottom = old;
        sp.capTop = old;    sp.bodyTop = old;
        cache.insert(theme, sp);
        return;
    }

    // 素材图是左右两根：左＝上管道（管口朝下），右＝下管道（管口朝上）
    const int half = sheet.width()/2;
    splitPipe(sheet.copy(0, 0, half, sheet.height()), false, sp.capBottom, sp.bodyBottom);
    splitPipe(sheet.copy(half, 0, sheet.width()-half, sheet.height()), true, sp.capTop, sp.bodyTop);
    cache.insert(theme, sp);
}

void PipePair::preloadSprites()
{
    ensureSprites();
}

PipePair::PipePair(qreal gap, qreal speed)
    :m_gap(gap),m_scored(false)
{
    Q_UNUSED(speed);
    ensureSprites();

    // 上管道高度随机，保证缝隙上下都有活动空间（可注入随机源用于复现测试）
    QRandomGenerator* rng = s_rng ? s_rng : QRandomGenerator::global();
    m_topH = rng->bounded(80, 320);
    m_bottomY = m_topH + m_gap;

    // 防止下管道高度过小或超出画面
    if(m_bottomY > kSceneHeight - 120){
        m_bottomY = kSceneHeight - 120;
        m_topH = m_bottomY - m_gap;
        if(m_topH < 80) m_topH = 80;
    }
    setPos(400,0);
}

PipePair::~PipePair()
{
}

QRectF PipePair::topRect() const
{
    return QRectF(0, 0, kPipeWidth, m_topH);
}

QRectF PipePair::bottomRect() const
{
    return QRectF(0, m_bottomY, kPipeWidth, kSceneHeight - m_bottomY);
}

void PipePair::move(qreal speed)
{
    setX(x() - speed);            // 速度可能是小数（如 2.2px/帧），用 qreal 累积避免截断
}

QPainterPath PipePair::shape() const
{
    // 组局部坐标内只含上下两段管体，中间缝隙不计入碰撞区域
    QPainterPath path;
    path.addRect(topRect());
    path.addRect(bottomRect());
    return path;
}

bool PipePair::collidesWithBird(Bird *bird)
{
    if(!bird) return false;
    // 由 Qt 统一做坐标转换与形状求交；配合 Bird::shape() 过滤掉贴图透明边缘
    return bird->collidesWithItem(this, Qt::IntersectsItemShape);
}

bool PipePair::isScored() const
{
    return m_scored;
}

void PipePair::markScored()
{
    m_scored = true;
}

QRectF PipePair::boundingRect() const
{
    // 整列范围，用于重绘/裁剪；碰撞不用它
    return QRectF(0, 0, kPipeWidth, kSceneHeight);
}

void PipePair::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);

    ensureSprites();
    const PipeSprites& sp = spriteCache().value(Skin::clamp(s_theme));
    if(sp.capBottom.isNull() || sp.capTop.isNull()) return;

    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);

    const qreal W = kPipeWidth;
    // 管口按宽度等比缩放，不随管道长度变形
    qreal capH = sp.capBottom.height() * (W / qMax(1, sp.capBottom.width()));
    capH = qBound<qreal>(10, capH, 32);
    qreal capH2 = sp.capTop.height() * (W / qMax(1, sp.capTop.width()));
    capH2 = qBound<qreal>(10, capH2, 32);

    // 上管道：管身 + 底部管口
    const qreal bodyH1 = qMax<qreal>(1, m_topH - capH);
    painter->drawPixmap(QRectF(0, 0, W, bodyH1), sp.bodyBottom, QRectF(sp.bodyBottom.rect()));
    painter->drawPixmap(QRectF(0, m_topH - capH, W, capH), sp.capBottom, QRectF(sp.capBottom.rect()));

    // 下管道：顶部管口 + 管身
    const qreal totalH2 = kSceneHeight - m_bottomY;
    const qreal bodyH2 = qMax<qreal>(1, totalH2 - capH2);
    painter->drawPixmap(QRectF(0, m_bottomY, W, capH2), sp.capTop, QRectF(sp.capTop.rect()));
    painter->drawPixmap(QRectF(0, m_bottomY + capH2, W, bodyH2), sp.bodyTop, QRectF(sp.bodyTop.rect()));
}