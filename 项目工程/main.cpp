#include <QApplication>
#include <QGraphicsView>
#include <QGraphicsProxyWidget>
#include <QPainter>
#include <QEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QShowEvent>
#include <QTimer>
#include "gamescene.h"
#include "gamecontroller.h"
#include "bird.h"
#include "scorecounter.h"

// 结束时的轻微震屏：只挪窗口位置，不改渲染；抖完自动回原位
class Shaker : public QObject
{
public:
    explicit Shaker(QWidget* w) : QObject(w), m_w(w), m_step(0)
    {
        m_timer.setInterval(24);
        connect(&m_timer,&QTimer::timeout,this,&Shaker::tick);
    }
    void shake()
    {
        if(!m_w) return;
        if(m_timer.isActive()){          // 抖动中再次触发：先归位再重来
            m_timer.stop();
            m_w->move(m_base);
        }
        m_base = m_w->pos();
        m_step = 0;
        m_timer.start();
    }
private:
    void tick()
    {
        static const int amp[] = {4,-4,3,-3,2,-2,1,-1,0};
        const int n = static_cast<int>(sizeof(amp)/sizeof(amp[0]));
        if(m_step >= n){
            m_timer.stop();
            m_w->move(m_base);
            return;
        }
        const int d = amp[m_step++];
        m_w->move(m_base.x()+d, m_base.y()+(d>0?-1:1));
    }

    QWidget* m_w;
    QPoint m_base;
    QTimer m_timer;
    int m_step;
};

// 可缩放视图：窗口大小自由改变，画面按 400x600 的比例整体等比缩放
class GameView : public QGraphicsView
{
public:
    explicit GameView(QGraphicsScene* s, QWidget* parent = nullptr)
        : QGraphicsView(s, parent)
    {
        setRenderHint(QPainter::Antialiasing, true);
        setRenderHint(QPainter::SmoothPixmapTransform, true);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setFrameShape(QFrame::NoFrame);
        setFocusPolicy(Qt::StrongFocus);      // 保证空格等键盘事件能进到 scene
        // 注意：不要在这里 setBackgroundBrush，view 自己的背景刷会盖掉场景的天空贴图
        // （窗口留白那条白边由 GameScene::drawBackground 统一覆盖，见那里）
        setMinimumSize(240,360);              // 允许缩放，但给个下限
        setWindowTitle("凤凰牌小鸟");
    }

protected:
    // 键盘统一交给场景处理，避免焦点落在按钮/滑块上导致空格失效
    void keyPressEvent(QKeyEvent* e) override
    {
        if(QGraphicsScene* sc = scene()){
            QCoreApplication::sendEvent(sc, e);
            return;
        }
        QGraphicsView::keyPressEvent(e);
    }

    // 点画面也能飞：先让基类处理（按钮/滑块照常响应），再判断是不是点在空白处
    void mousePressEvent(QMouseEvent* e) override
    {
        QGraphicsView::mousePressEvent(e);

        if(e->button() != Qt::LeftButton) return;
        QGraphicsScene* sc = scene();
        if(!sc) return;

        // 命中了按钮/面板（代理控件或高层图元）就不要再合成空格，否则点“帮助”会顺带开一局
        const QList<QGraphicsItem*> hits = items(e->pos());
        for(QGraphicsItem* it : hits){
            if(!it) continue;
            if(it->type() == QGraphicsProxyWidget::Type) return;
            if(it->zValue() >= 15) return;
        }

        setFocus(Qt::MouseFocusReason);
        QKeyEvent ke(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
        QCoreApplication::sendEvent(sc, &ke);
    }

    void resizeEvent(QResizeEvent* e) override
    {
        QGraphicsView::resizeEvent(e);
        fitScene();
    }

    void showEvent(QShowEvent* e) override
    {
        QGraphicsView::showEvent(e);
        fitScene();
    }

    void changeEvent(QEvent* e) override
    {
        QGraphicsView::changeEvent(e);
        // 窗口失焦后重新激活时自动把焦点还给视图，避免空格键暂时失效
        if(e->type() == QEvent::ActivationChange && isActiveWindow())
            setFocus(Qt::OtherFocusReason);
    }

private:
    void fitScene()
    {
        if(!scene()) return;
        fitInView(scene()->sceneRect(), Qt::KeepAspectRatio);
    }
};

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setApplicationName("凤凰牌小鸟");

    GameScene scene;
    scene.setSceneRect(0,0,400,600);
    scene.initScene();

    // 小鸟用堆对象，交给场景管理生命周期（场景析构会自动 delete，避免栈对象被场景重复释放）
    Bird* bird = new Bird();
    scene.addItem(bird);

    ScoreCounter sc;

    GameController ctl;
    ctl.bindScene(&scene);
    ctl.bindBird(bird);
    ctl.bindScoreCounter(&sc);

    // ★ 关键：把控制器反向绑定给场景，否则场景里所有按钮/键盘回调都因为 m_ctl == nullptr 而失效
    scene.bindController(&ctl);

    ctl.init();

    GameView view(&scene);
    view.resize(400,600);

    // 结束页轻微震屏
    Shaker shaker(&view);
    QObject::connect(&scene, &GameScene::shakeRequested, &view, [&shaker](){ shaker.shake(); });

    view.show();
    view.setFocus();
    view.activateWindow();

    return a.exec();
}