#ifndef PIPE_H
#define PIPE_H

#include <QGraphicsItem>
#include <QPainterPath>
#include <QPixmap>

class Bird;
class QPainter;
class QRandomGenerator;

// 一组管道：上管道 + 下管道，中间留 gap 的缝隙。
// 碰撞判定只针对上下两段管道实体，不能整列判定（否则穿缝也必死）。
class PipePair : public QGraphicsItem
{
public:
    static const int kPipeWidth = 62;   // 管道宽度（400 宽场景下比原版按比例加粗一点，更好看也更好穿）
    static const int kSceneHeight = 600;

    static void setGlobalTheme(int theme);   // 换皮肤：切换管口/管身切片
    static void preloadSprites();            // 空闲时预切当前主题切片，避免第一局首帧扫描 PNG
    static void setRandomGenerator(QRandomGenerator* gen); // 注入随机源（测试可复现），nullptr 恢复全局源

    PipePair(qreal gap, qreal speed);
    ~PipePair()override;

    void move(qreal speed);
    bool collidesWithBird(Bird* bird);
    bool isScored()const;
    void markScored();
    qreal gapTop() const { return m_topH; }       // 间隙上边界
    qreal gapBottom() const { return m_bottomY; } // 间隙下边界

    QRectF boundingRect() const override;
    QPainterPath shape() const override;     // 精确碰撞轮廓：仅上下两段管体，不含中间间隙
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget = nullptr) override;

private:
    QRectF topRect() const;             // 上管道在本图元坐标系里的矩形
    QRectF bottomRect() const;          // 下管道在本图元坐标系里的矩形

    qreal m_gap;
    bool m_scored = false;
    qreal m_topH = 0;                   // 上管道高度
    qreal m_bottomY = 0;                // 下管道起始 y

    // 管道贴图按“管口 + 管身”拆开，管身可以纵向拉伸而管口不变形。
    // 贴图不能做成 static 成员：QPixmap 在 QGuiApplication 之前构造会直接 fatal 崩溃，
    // 所以真正的缓存放在 pipe.cpp 的函数内静态变量里（首次用到时才创建）。
    // 按主题缓存而非换主题时整体丢弃，避免来回切换皮肤时反复逐像素扫描贴图。
    static int s_theme;
    static void ensureSprites();
};

#endif // PIPE_H