#include "gamescene.h"
#include "gamecontroller.h"
#include "audiomanager.h"

#include <QGraphicsProxyWidget>
#include <QGraphicsView>
#include <QGraphicsSceneMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QGraphicsDropShadowEffect>
#include <QPropertyAnimation>
#include <QAbstractAnimation>
#include <QTimer>
#include <QPointer>
#include <QFont>
#include <QApplication>
#include <QPalette>
#include <algorithm>
#include <cmath>
#include <QtMath>

// 面板底板：命中鼠标就吃掉事件。
// 否则 QGraphicsRectItem 默认“忽略”点击，事件会继续往下传，
// 点在面板空白处会误触面板底下的按钮（比如结束页的“难度”）。
class PanelBg : public QGraphicsRectItem
{
public:
    PanelBg(const QRectF& r, const QColor& c) : QGraphicsRectItem(r)
    {
        setPen(Qt::NoPen);
        setBrush(c);
        setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
    }
protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* e) override { e->accept(); }
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* e) override { e->accept(); }
};

// 统一销毁：图元直接删；按钮要连它所在的 QGraphicsProxyWidget 一起删，
// 不能只 delete QPushButton（否则代理里留下野指针，二次进入界面就崩）
namespace {

template <typename T>
void destroyItem(QGraphicsScene* scene, T*& item)
{
    if(!item) return;
    scene->removeItem(item);
    delete item;
    item = nullptr;
}

template <typename T>
void destroyProxyWidget(QGraphicsScene* scene, T*& w)
{
    if(!w) return;
    if(QGraphicsProxyWidget* proxy = w->graphicsProxyWidget()){
        scene->removeItem(proxy);
        // 这些按钮的 clicked 槽会调用本函数，发送信号的按钮此刻仍在
        // QGraphicsProxyWidget 的鼠标/信号派发栈上。同步 delete 会在槽返回后
        // 访问已释放的 QObject，导致 Qt6Core 中的野指针崩溃。延迟到事件循环
        // 下一轮再销毁代理（代理会连带销毁里面的控件）。
        proxy->deleteLater();
    }else{
        w->deleteLater();
    }
    w = nullptr;
}

}

namespace
{
// 7 套主题色，和素材的 青/绿/橙/粉/紫/红/黄 一一对应
const QColor kAccent[7] = {
    QColor("#00b8d4"), QColor("#43a047"), QColor("#fb8c00"),
    QColor("#ec407a"), QColor("#8e24aa"), QColor("#e53935"), QColor("#f9a825")
};

QColor accentOf(int theme)
{
    int i = Skin::clamp(theme);
    return kAccent[i];
}

const QPixmap& gameOverPixmap()
{
    static const QPixmap pm(QStringLiteral(":/assets/images/gameover.png"));
    return pm;
}

QString diffName(int d)
{
    static const char* names[3] = {"简单","普通","困难"};
    if(d < 0 || d > 2) d = 1;
    return QString::fromUtf8(names[d]);
}

void addTextShadow(QGraphicsTextItem *item)
{
    if(!item) return;
    auto *e = new QGraphicsDropShadowEffect(item);
    e->setOffset(1, 2);
    e->setBlurRadius(4);
    e->setColor(QColor(0, 0, 0, 135));
    item->setGraphicsEffect(e);
}
}

GameScene::GameScene(QObject *parent)
    :QGraphicsScene(parent)
{
    setSceneRect(0,0,400,600);
    setItemIndexMethod(QGraphicsScene::NoIndex);   // 场景里 item 很少，关掉 BSP 减少刷新时的分块重绘

    m_fx = new FxItem();
    addItem(m_fx);
    m_fxTimer = new QTimer(this);
    m_fxTimer->setInterval(16);
    connect(m_fxTimer, &QTimer::timeout, this, [this](){ advanceFx(16); });
    m_fxTimer->start();
}

GameScene::~GameScene()
{
}

void GameScene::bindController(GameController *ctl)
{
    m_ctl = ctl;
}

void GameScene::initScene()
{
    if(m_ctl) setSkin(m_ctl->cfg().theme, m_ctl->cfg().night);
    else      setSkin(1, false);
    setAutoScroll(true);
    // 预热倒计时大号字体与文字图元，避免第一局点“开始”时首次创建卡顿
    showCountdownUi(3);
    hideCountdownUi();
}

void GameScene::advanceFx(qreal dtMs)
{
    if(m_fx) m_fx->step(dtMs);
    if(m_autoScroll){
        m_bgScroll += dtMs * 0.022;   // 标题/结束页缓慢飘动，画面不再是一张死图
        update();
    }
}

// ---------------------------------------------------------------- 皮肤 / 背景
void GameScene::setSkin(int theme, bool night)
{
    m_theme = Skin::clamp(theme);
    m_night = night;

    // 素材里的 *-sky.png 是纯色带占位图，直接拉伸会出现明显横向硬边；
    // 改为按主题主色生成平滑渐变天空，7 套皮肤切换时色彩差异一眼可见。
    const QColor top = accentOf(m_theme);
    const QColor mid = top.lighter(148);
    const QColor bot = QColor::fromHsl(top.hue(), qMin(255, top.saturation() * 3 / 4), 222);
    QImage skyImg(400, 600, QImage::Format_ARGB32);
    {
        QLinearGradient g(QPointF(0, 0), QPointF(0, 600));
        g.setColorAt(0.0, top);
        g.setColorAt(0.55, mid);
        g.setColorAt(1.0, bot);
        QPainter sp(&skyImg);
        sp.fillRect(skyImg.rect(), g);
        QRadialGradient sun(QPointF(320, 110), 220);
        sun.setColorAt(0, QColor(255, 255, 255, 80));
        sun.setColorAt(1, QColor(255, 255, 255, 0));
        sp.setPen(Qt::NoPen);
        sp.setBrush(QBrush(sun));
        sp.drawRect(skyImg.rect());
    }
    m_sky = QPixmap::fromImage(skyImg);
    m_scaledSky = QPixmap();          // 背景变了，缩放缓存失效
    m_scaledSkyArea = QRectF();
    applyThemeStyle();
    update();
}

void GameScene::drawBackground(QPainter *painter, const QRectF &rect)
{
    Q_UNUSED(rect);
    painter->save();

    // 天空必须画在一个“稳定”的矩形上：只有当窗口尺寸变化时它才变。
    // 如果按本次暴露区域（rect）去拉伸贴图，局部重绘时色带位置会跳，
    // 屏幕上就出现一块块浅色矩形 / 白线（之前那个“倒计时右边一条白线”就是它）。
    QRectF area = sceneRect();
    for(QGraphicsView* v : views()){
        if(!v) continue;
        area = area.united(v->mapToScene(v->viewport()->rect()).boundingRect());
    }

    if(!m_sky.isNull()){
        // 按视口尺寸缓存缩放结果：窗口大小不变时，局部重绘不再重复做高质量缩放
        const QSize sz = area.size().toSize();
        if(m_scaledSky.isNull() || m_scaledSkyArea != area || m_scaledSky.size() != sz){
            m_scaledSky = m_sky.scaled(sz.isEmpty() ? QSize(1,1) : sz,
                                       Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            m_scaledSkyArea = area;
        }
        painter->drawPixmap(area, m_scaledSky, QRectF(m_scaledSky.rect()));
    }else{
        painter->fillRect(area, QColor("#7ec0ee"));
    }

    painter->setRenderHint(QPainter::Antialiasing, true);

    if(m_night){
        painter->fillRect(area, QColor(6,12,44,150));
        static const QPointF stars[] = {
            {36,52},{92,26},{148,74},{206,38},{262,90},{318,50},{366,116},
            {58,142},{300,160},{124,196},{170,120},{340,175}
        };
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(255,255,255,195));
        for(const QPointF& s : stars){
            if(area.contains(s)) painter->drawEllipse(s, 1.6, 1.6);
        }
        // 月亮
        painter->setBrush(QColor(255,246,200));
        painter->drawEllipse(QPointF(330, 82), 18, 18);
        painter->setBrush(QColor(12, 20, 56, 210));
        painter->drawEllipse(QPointF(337, 76), 15, 15);
    }

    // 远景起伏山丘（最慢视差）
    const qreal hillOff = std::fmod(m_bgScroll * 0.12, 400.0);
    painter->setPen(Qt::NoPen);
    painter->setBrush(m_night ? QColor(24, 44, 76, 190) : QColor(110, 180, 140, 110));
    QPolygonF hill;
    hill << QPointF(area.left(), area.bottom());
    for(qreal x = area.left() - 40; x <= area.right() + 40; x += 20){
        const qreal ph = (x + hillOff) / 95.0;
        hill << QPointF(x, 468 + qSin(ph) * 22 + qSin(ph * 0.43) * 18);
    }
    hill << QPointF(area.right() + 40, area.bottom());
    painter->drawPolygon(hill);

    // 两层视差云：近云更快，画面立刻有纵深
    auto drawCloud = [&](qreal cx, qreal cy, qreal s, const QColor &c){
        painter->setBrush(c);
        painter->drawEllipse(QRectF(cx - 30*s, cy - 10*s, 60*s, 24*s));
        painter->drawEllipse(QRectF(cx - 22*s, cy - 20*s, 34*s, 28*s));
        painter->drawEllipse(QRectF(cx - 4*s,  cy - 26*s, 32*s, 34*s));
        painter->drawEllipse(QRectF(cx + 12*s, cy - 16*s, 26*s, 24*s));
    };
    painter->setPen(Qt::NoPen);
    const QColor cloudColor = m_night ? QColor(190, 205, 235, 55) : QColor(255, 255, 255, 175);
    for(int i = 0; i < 7; ++i){
        const qreal speed = (i % 2 == 0) ? 0.16 : 0.30;
        qreal cx = std::fmod(i * 83 + 27 - m_bgScroll * speed, 560.0);
        if(cx < -80) cx += 560.0;
        cx -= 40;
        drawCloud(cx, 55 + (i * 47) % 150, 0.60 + (i % 3) * 0.22, cloudColor);
    }

    // 滚动地面：与管道同速，鸟落到 y=560 正好贴地
    const qreal gy = 560;
    painter->fillRect(QRectF(area.left(), gy, area.width(), area.bottom() - gy),
                      m_night ? QColor(62, 80, 52) : QColor(222, 187, 112));
    painter->fillRect(QRectF(area.left(), gy, area.width(), 7),
                      m_night ? QColor(60, 115, 68) : QColor(112, 190, 76));
    painter->setPen(QPen(m_night ? QColor(35, 70, 45) : QColor(75, 130, 50), 2));
    painter->drawLine(QPointF(area.left(), gy), QPointF(area.right(), gy));
    const qreal stripeOff = std::fmod(m_bgScroll, 26.0);
    painter->setPen(QPen(m_night ? QColor(45, 60, 38, 90) : QColor(180, 140, 70, 110), 3));
    for(qreal x = area.left() - 40; x < area.right() + 60; x += 26)
        painter->drawLine(QPointF(x - stripeOff, gy + 9), QPointF(x - stripeOff - 12, area.bottom()));

    painter->restore();
}

// ---------------------------------------------------------------- 控件样式
QString GameScene::btnStyle() const
{
    const QColor a = accentOf(m_theme);
    return QString(
        "QPushButton{background:#ffffff;color:#22282e;border:2px solid %1;"
        "border-radius:9px;font-size:13px;font-weight:600;}"
        "QPushButton:hover{background:%1;color:#ffffff;}"
        "QPushButton:pressed{background:%2;color:#ffffff;}")
        .arg(a.name(), a.darker(125).name());
}

QString GameScene::btnStyleAccent() const
{
    const QColor a = accentOf(m_theme);
    return QString(
        "QPushButton{background:%1;color:#ffffff;border:2px solid %2;"
        "border-radius:9px;font-size:13px;font-weight:600;}")
        .arg(a.name(), a.darker(125).name());
}

void GameScene::applySliderStyle()
{
    const QColor a = accentOf(m_theme);
    const QString style = QString(
        "QSlider::groove:horizontal{height:6px;background:#ffffff;border-radius:3px;}"
        "QSlider::sub-page:horizontal{background:%1;border-radius:3px;}"
        "QSlider::handle:horizontal{width:16px;height:16px;margin:-6px 0;border-radius:8px;"
        "background:%1;border:2px solid #ffffff;}").arg(a.name());
    if(m_sliderVolTitle) m_sliderVolTitle->setStyleSheet(style);
    if(m_sliderVolOver)  m_sliderVolOver->setStyleSheet(style);
}

void GameScene::applyThemeStyle()
{
    // 提示文字跟着昼夜走：白天用深色（浅色天空上才看得清），夜晚用浅色
    const QColor tipColor = m_night ? QColor(235,242,255) : QColor(24,52,24);
    if(m_tipSpace)   m_tipSpace->setDefaultTextColor(tipColor);
    // m_tipRestart 在结束页的深色横带上，固定白色，不跟着昼夜改

    for(QPushButton* b : m_allButtons){
        if(!b) continue;
        bool accent = false;
        if(b == m_btnRankEasy)   accent = (m_rankDiff == DIFF_EASY);
        if(b == m_btnRankNormal) accent = (m_rankDiff == DIFF_NORMAL);
        if(b == m_btnRankHard)   accent = (m_rankDiff == DIFF_HARD);
        b->setStyleSheet(accent ? btnStyleAccent() : btnStyle());
    }
    applySliderStyle();
}

QPushButton* GameScene::createButton(const QString& text, qreal x, qreal y,
                                     qreal w, qreal h, qreal z)
{
    QPushButton* btn = new QPushButton(text);
    btn->setFocusPolicy(Qt::NoFocus);      // 关键：焦点留在场景，空格键不会被按钮吃掉
    btn->setFixedSize(static_cast<int>(w),static_cast<int>(h));
    btn->setCursor(Qt::PointingHandCursor);

    // 圆角四角露白：QGraphicsProxyWidget 在画控件前会拿调色板的 Window 色把整个
    // 控件矩形铺一遍，圆角外面那四个小三角就变成白块。把控件底色设透明，
    // 只让 styleSheet 画的圆角矩形可见，四个角才是真的透出背景。
    btn->setAutoFillBackground(false);
    btn->setAttribute(Qt::WA_NoSystemBackground, true);
    btn->setAttribute(Qt::WA_TranslucentBackground, true);
    QPalette pal = btn->palette();
    pal.setColor(QPalette::Window, Qt::transparent);
    pal.setColor(QPalette::Base, Qt::transparent);
    btn->setPalette(pal);

    btn->setStyleSheet(btnStyle());

    QGraphicsProxyWidget* proxy = addWidget(btn);
    proxy->setPos(x,y);
    proxy->setZValue(z);
    m_allButtons.append(btn);
    return btn;
}

void GameScene::destroyButton(QPushButton *&w)
{
    if(!w) return;
    m_allButtons.removeAll(w);
    destroyProxyWidget(this, w);
}

void GameScene::resetSceneFull()
{
    hideTitleUi();
    hidePauseUi();
    hideGameOverUi();
    hideHelpPanel();
    hideRankPanel();
    hideCountdownUi();
    m_panelOpened = false;
    update();
}

// ---------------------------------------------------------------- 标题界面
void GameScene::showTitleUi(int bestScore, Difficulty curDiff, int totalCoins)
{
    m_bestScore = bestScore;
    m_totalCoins = totalCoins;
    if(!m_titleText)
    {
        m_titleText = addText("FLY BIRD");
        QFont f; f.setPointSize(25); f.setBold(true);
        m_titleText->setFont(f);
        m_titleText->setDefaultTextColor(Qt::white);
        addTextShadow(m_titleText);
    }
    m_titleText->setPos((400 - m_titleText->boundingRect().width())/2, 26);
    m_titleText->show();

    if(!m_bestText)
    {
        m_bestText = addText(QString());
        QFont fBest;fBest.setPointSize(16);
        m_bestText->setFont(fBest);
        m_bestText->setDefaultTextColor(Qt::white);
        addTextShadow(m_bestText);
    }
    m_bestText->setPlainText(QString("最佳：%1   ·   金币：%2").arg(bestScore).arg(totalCoins));
    m_bestText->setPos((400-m_bestText->boundingRect().width())/2,110);
    m_bestText->show();

    if(!m_tipSpace)
    {
        m_tipSpace = addText("空格 / 点画面 开始  ·  游戏中 P 暂停");
        QFont fTip;fTip.setPointSize(14);
        m_tipSpace->setFont(fTip);
        m_tipSpace->setDefaultTextColor(QColor(24,52,24));   // 浅色天空上用深色，白字会看不清
    }
    m_tipSpace->setPos((400-m_tipSpace->boundingRect().width())/2,158);
    m_tipSpace->show();

    if(!m_btnStart)
    {
        m_btnStart = createButton("开始游戏", 120, 430, 160, 48);
        connect(m_btnStart,&QPushButton::clicked,this,&GameScene::slotBtnStart);
    }
    m_btnStart->show();

    // 第一排：帮助 / 排行榜 / 难度
    if(!m_btnHelpTitle)
    {
        m_btnHelpTitle = createButton("帮助", 16, 488, 84, 34);
        connect(m_btnHelpTitle,&QPushButton::clicked,this,&GameScene::slotBtnHelp);
    }
    m_btnHelpTitle->show();

    if(!m_btnRankTitle)
    {
        m_btnRankTitle = createButton("排行榜", 108, 488, 84, 34);
        connect(m_btnRankTitle,&QPushButton::clicked,this,&GameScene::slotBtnRank);
    }
    m_btnRankTitle->show();

    if(!m_btnDiffSel)
    {
        m_btnDiffSel = createButton(QString(), 200, 488, 184, 34);
        connect(m_btnDiffSel,&QPushButton::clicked,this,&GameScene::slotDiffChange);
    }
    m_btnDiffSel->setText(QString("难度：%1").arg(diffName(static_cast<int>(curDiff))));
    m_btnDiffSel->show();

    // 第二排：主题 / 昼夜 / 存档位
    if(!m_btnTheme)
    {
        m_btnTheme = createButton(QString(), 16, 526, 84, 34);
        connect(m_btnTheme,&QPushButton::clicked,this,&GameScene::slotThemeChange);
    }
    if(!m_btnNight)
    {
        m_btnNight = createButton(QString(), 108, 526, 84, 34);
        connect(m_btnNight,&QPushButton::clicked,this,&GameScene::slotNightToggle);
    }
    if(!m_btnProfile)
    {
        m_btnProfile = createButton(QString(), 200, 526, 184, 34);
        connect(m_btnProfile,&QPushButton::clicked,this,&GameScene::slotProfileChange);
    }
    if(m_ctl){
        refreshThemeLabel(m_ctl->cfg().theme, m_ctl->cfg().night);
        refreshProfileLabel(m_ctl->cfg().curP().name);
    }
    m_btnTheme->show();
    m_btnNight->show();
    m_btnProfile->show();

    // 第三排：音效开关 / 音乐开关 / 音量
    if(!m_btnVolToggleTitle)
    {
        m_btnVolToggleTitle = createButton(QString(), 16, 564, 84, 34);
        connect(m_btnVolToggleTitle,&QPushButton::clicked,this,&GameScene::slotVolMuteToggle);
    }
    if(!m_btnBgmTitle)
    {
        m_btnBgmTitle = createButton(QString(), 104, 564, 84, 34);
        connect(m_btnBgmTitle,&QPushButton::clicked,this,&GameScene::slotBgmToggle);
    }
    refreshBgmLabel();
    m_btnVolToggleTitle->setText(AudioManager::instance()->isMuted() ? "音效：关" : "音效：开");
    m_btnVolToggleTitle->show();
    m_btnBgmTitle->show();

    if(!m_sliderVolTitle)
    {
        m_sliderVolTitle = new QSlider(Qt::Horizontal);
        m_sliderVolTitle->setFocusPolicy(Qt::NoFocus);
        m_sliderVolTitle->setRange(0,100);
        m_sliderVolTitle->setValue(AudioManager::instance()->getVolume());
        m_sliderVolTitle->setFixedSize(192,28);
        // 同上：滑块控件本身也不许刷白底，否则又是一个白方块
        m_sliderVolTitle->setAutoFillBackground(false);
        m_sliderVolTitle->setAttribute(Qt::WA_NoSystemBackground, true);
        m_sliderVolTitle->setAttribute(Qt::WA_TranslucentBackground, true);
        QPalette sp = m_sliderVolTitle->palette();
        sp.setColor(QPalette::Window, Qt::transparent);
        sp.setColor(QPalette::Base, Qt::transparent);
        m_sliderVolTitle->setPalette(sp);
        QGraphicsProxyWidget* proxySlider = addWidget(m_sliderVolTitle);
        proxySlider->setPos(192,567);
        proxySlider->setZValue(20);
        connect(m_sliderVolTitle,&QSlider::valueChanged,this,&GameScene::slotVolSliderChange);
    }
    applySliderStyle();
    m_sliderVolTitle->show();
}

void GameScene::hideTitleUi()
{
    if(m_titleText) m_titleText->hide();
    if(m_bestText) m_bestText->hide();
    if(m_tipSpace) m_tipSpace->hide();
    if(m_btnStart) m_btnStart->hide();
    if(m_btnHelpTitle) m_btnHelpTitle->hide();
    if(m_btnRankTitle) m_btnRankTitle->hide();
    if(m_btnVolToggleTitle) m_btnVolToggleTitle->hide();
    if(m_btnBgmTitle) m_btnBgmTitle->hide();
    if(m_sliderVolTitle) m_sliderVolTitle->hide();
    if(m_btnDiffSel) m_btnDiffSel->hide();
    if(m_btnTheme) m_btnTheme->hide();
    if(m_btnNight) m_btnNight->hide();
    if(m_btnProfile) m_btnProfile->hide();
    update();      // 整场景重绘，避免控件隐藏后残留旧像素
}

void GameScene::refreshDifficultyLabel(Difficulty d)
{
    const QString txt = QString("难度：%1").arg(diffName(static_cast<int>(d)));
    if(m_btnDiffSel)  m_btnDiffSel->setText(txt);
    if(m_btnDiffOver) m_btnDiffOver->setText(txt);
}

void GameScene::refreshThemeLabel(int theme, bool night)
{
    const QString themeTxt = QString("主题：%1").arg(Skin::name(theme));
    const QString nightTxt = night ? QStringLiteral("夜晚") : QStringLiteral("白天");
    if(m_btnTheme)     m_btnTheme->setText(themeTxt);
    if(m_btnNight)     m_btnNight->setText(nightTxt);
    if(m_btnThemeOver) m_btnThemeOver->setText(themeTxt);
    if(m_btnNightOver) m_btnNightOver->setText(nightTxt);
}

void GameScene::refreshProfileLabel(const QString &name)
{
    if(m_btnProfile)     m_btnProfile->setText(QString("存档：%1").arg(name));
    if(m_btnProfileOver) m_btnProfileOver->setText(QString("换玩家：%1").arg(name));
}

void GameScene::refreshBestLabel(int best)
{
    m_bestScore = best;
    if(!m_bestText) return;
    m_bestText->setPlainText(QString("最佳：%1   ·   金币：%2").arg(best).arg(m_totalCoins));
    m_bestText->setPos((400-m_bestText->boundingRect().width())/2,110);
}

void GameScene::refreshTotalCoins(int coins)
{
    m_totalCoins = coins;
    if(m_bestText) refreshBestLabel(m_bestScore);
}

// ---------------------------------------------------------------- 游戏内暂停入口
void GameScene::showPauseHud()
{
    if(!m_btnPauseHud){
        m_btnPauseHud = createButton("暂停  P", 12, 10, 88, 34, 13);
        connect(m_btnPauseHud,&QPushButton::clicked,this,&GameScene::slotBtnPause);
    }
    m_btnPauseHud->setText("暂停  P");
    m_btnPauseHud->show();

    if(!m_hudBest){
        m_hudBest = addText(QString());
        QFont f; f.setPointSize(11); f.setBold(true);
        m_hudBest->setFont(f);
        m_hudBest->setDefaultTextColor(QColor(255, 255, 255, 225));
        m_hudBest->setZValue(12);
        m_hudBest->setPos(14, 48);
    }
    if(!m_hudInfo){
        m_hudInfo = addText(QString());
        QFont f; f.setPointSize(12); f.setBold(true);
        m_hudInfo->setFont(f);
        m_hudInfo->setDefaultTextColor(QColor(255, 255, 255, 235));
        m_hudInfo->setZValue(12);
        m_hudInfo->setPos(14, 490);
    }
    m_hudBest->show();
    m_hudInfo->show();
}

void GameScene::hidePauseHud()
{
    if(m_btnPauseHud) m_btnPauseHud->hide();
    hideHud();
}

void GameScene::refreshHud(int coins, int combo, int best, const QString &buff)
{
    if(m_hudBest) m_hudBest->setPlainText(QString("最佳：%1").arg(best));
    if(!m_hudInfo) return;
    QString txt = QString("金币：%1    连击：%2").arg(coins).arg(combo);
    if(!buff.isEmpty()) txt += QString("\n%1").arg(buff);
    m_hudInfo->setPlainText(txt);
}

void GameScene::hideHud()
{
    if(m_hudBest) m_hudBest->hide();
    if(m_hudInfo) m_hudInfo->hide();
}

// ---------------------------------------------------------------- 暂停界面
void GameScene::showPauseUi()
{
    hidePauseUi();

    m_pauseMask = addRect(0,0,400,600,QPen(Qt::NoPen),QColor(0,0,0,140));
    m_pauseMask->setZValue(10);

    m_pauseText = addText("已暂停");
    QFont f;f.setBold(true);f.setPointSize(24);
    m_pauseText->setFont(f);
    m_pauseText->setDefaultTextColor(Qt::white);
    m_pauseText->setPos((400-m_pauseText->boundingRect().width())/2,220);
    m_pauseText->setZValue(11);

    m_btnContinue = createButton("继续", 105, 300, 90, 38, 21);
    connect(m_btnContinue,&QPushButton::clicked,this,&GameScene::slotBtnContinue);

    m_btnHelpPause = createButton("帮助", 205, 300, 90, 38, 21);
    connect(m_btnHelpPause,&QPushButton::clicked,this,&GameScene::slotBtnHelp);
    update();
}

void GameScene::hidePauseUi()
{
    destroyItem(this,m_pauseMask);
    destroyItem(this,m_pauseText);
    destroyButton(m_btnContinue);
    destroyButton(m_btnHelpPause);
    update();      // 同上：删掉遮罩后强制重绘整屏
}

// ---------------------------------------------------------------- 结束界面
void GameScene::animateTextIn(QGraphicsTextItem* item, qreal finalY, int delayMs)
{
    if(!item) return;
    item->setPos(item->x(), finalY + 18);
    item->setOpacity(0.0);

    QTimer::singleShot(delayMs, item, [item, finalY](){
        auto* pa = new QPropertyAnimation(item, "pos", item);
        pa->setDuration(380);
        pa->setStartValue(QPointF(item->x(), finalY + 18));
        pa->setEndValue(QPointF(item->x(), finalY));
        pa->setEasingCurve(QEasingCurve::OutCubic);
        pa->start(QAbstractAnimation::DeleteWhenStopped);

        auto* po = new QPropertyAnimation(item, "opacity", item);
        po->setDuration(320);
        po->setStartValue(0.0);
        po->setEndValue(1.0);
        po->start(QAbstractAnimation::DeleteWhenStopped);
    });
}

void GameScene::showGameOverUi(int curScore, int best, bool isNewRecord, Difficulty curDiff,
                               int coins, int maxCombo)
{
    hideGameOverUi();

    const QPixmap& goPic = gameOverPixmap();
    if(!goPic.isNull()){
        m_gameOverImg = addPixmap(goPic);
        m_gameOverImg->setPos((400-goPic.width())/2.0, 150);
        m_gameOverImg->setZValue(5);
    }

    m_gameOverBg = addRect(0, 232, 400, 172, QPen(Qt::NoPen), QColor(10,14,18,165));   // 整条横带，避免出现一块矩形边缘
    m_gameOverBg->setZValue(4);

    QFont ftip;ftip.setPointSize(15);ftip.setBold(true);

    m_textCurScore = addText(QString("本局  %1").arg(curScore));
    m_textCurScore->setFont(ftip);
    m_textCurScore->setDefaultTextColor(Qt::white);
    m_textCurScore->setPos((400-m_textCurScore->boundingRect().width())/2, 246);
    m_textCurScore->setZValue(5);

    m_textBestScore = addText(QString("最佳  %1").arg(best));
    m_textBestScore->setFont(ftip);
    m_textBestScore->setDefaultTextColor(Qt::white);
    m_textBestScore->setPos((400-m_textBestScore->boundingRect().width())/2, 278);
    m_textBestScore->setZValue(5);

    QFont fst; fst.setPointSize(12);
    m_textStats = addText(QString("本局金币 %1   ·   最高连击 %2").arg(coins).arg(maxCombo));
    m_textStats->setFont(fst);
    m_textStats->setDefaultTextColor(QColor(255, 220, 110));
    m_textStats->setPos((400-m_textStats->boundingRect().width())/2, 312);
    m_textStats->setZValue(5);

    if(isNewRecord){
        m_textNewRecord = addText("★ 新纪录！ ★");
        QFont fn;fn.setPointSize(15);fn.setBold(true);
        m_textNewRecord->setFont(fn);
        m_textNewRecord->setDefaultTextColor(QColor(255,214,0));
        m_textNewRecord->setPos((400-m_textNewRecord->boundingRect().width())/2, 338);
        m_textNewRecord->setZValue(5);
    }

    m_tipRestart = addText("按空格 / 点画面 重新开始");
    QFont ft2;ft2.setPointSize(12);
    m_tipRestart->setFont(ft2);
    m_tipRestart->setDefaultTextColor(Qt::white);   // 这行在深色横带上，必须是白字
    m_tipRestart->setPos((400-m_tipRestart->boundingRect().width())/2, 372);
    m_tipRestart->setZValue(5);

    // 结束页第一排四个按钮：重新开始 / 帮助 / 排行榜 / 分享成绩。
    // “帮助”复用标题页的同一份玩法速览，关闭面板后仍回到本局结束页。
    m_btnReStartOver = createButton("重新开始", 16, 440, 86, 40);
    connect(m_btnReStartOver,&QPushButton::clicked,this,&GameScene::slotBtnReStart);

    m_btnHelpOver = createButton("帮助", 110, 440, 86, 40);
    connect(m_btnHelpOver,&QPushButton::clicked,this,&GameScene::slotBtnHelp);

    m_btnRankOver = createButton("排行榜", 204, 440, 86, 40);
    connect(m_btnRankOver,&QPushButton::clicked,this,&GameScene::slotBtnRank);

    m_btnShareOver = createButton("分享成绩", 298, 440, 86, 40);
    connect(m_btnShareOver,&QPushButton::clicked,this,&GameScene::slotBtnShare);

    // 第二排：难度 + 换玩家（结束页也能直接切存档位，不用回标题页）
    m_btnDiffOver = createButton(QString("难度：%1").arg(diffName(static_cast<int>(curDiff))),
                                 16, 486, 176, 34);
    connect(m_btnDiffOver,&QPushButton::clicked,this,&GameScene::slotDiffChange);

    m_btnProfileOver = createButton(QString(), 208, 486, 176, 34);
    connect(m_btnProfileOver,&QPushButton::clicked,this,&GameScene::slotProfileChange);
    if(m_ctl) m_btnProfileOver->setText(QString("换玩家：%1").arg(m_ctl->cfg().curP().name));
    else      m_btnProfileOver->setText("换玩家");

    // 第三排：主题 + 昼夜（结束页直接换皮肤，不用回标题页）
    m_btnThemeOver = createButton(QString(), 16, 528, 176, 34);
    connect(m_btnThemeOver,&QPushButton::clicked,this,&GameScene::slotThemeChange);

    m_btnNightOver = createButton(QString(), 208, 528, 176, 34);
    connect(m_btnNightOver,&QPushButton::clicked,this,&GameScene::slotNightToggle);
    if(m_ctl) refreshThemeLabel(m_ctl->cfg().theme, m_ctl->cfg().night);

    // 第四排：音量（静音开关 + 音乐开关 + 滑块）
    m_btnVolOver = createButton(QString(), 16, 566, 88, 30);
    connect(m_btnVolOver,&QPushButton::clicked,this,&GameScene::slotVolMuteToggle);
    m_btnVolOver->setText(AudioManager::instance()->isMuted() ? "音效：关" : "音效：开");

    m_btnBgmOver = createButton(QString(), 108, 566, 88, 30);
    connect(m_btnBgmOver,&QPushButton::clicked,this,&GameScene::slotBgmToggle);
    refreshBgmLabel();

    m_sliderVolOver = new QSlider(Qt::Horizontal);
    m_sliderVolOver->setFocusPolicy(Qt::NoFocus);
    m_sliderVolOver->setRange(0,100);
    m_sliderVolOver->setValue(AudioManager::instance()->getVolume());
    m_sliderVolOver->setFixedSize(172,24);
    m_sliderVolOver->setAutoFillBackground(false);
    m_sliderVolOver->setAttribute(Qt::WA_NoSystemBackground, true);
    m_sliderVolOver->setAttribute(Qt::WA_TranslucentBackground, true);
    {
        QPalette sp2 = m_sliderVolOver->palette();
        sp2.setColor(QPalette::Window, Qt::transparent);
        sp2.setColor(QPalette::Base, Qt::transparent);
        m_sliderVolOver->setPalette(sp2);
    }
    {
        QGraphicsProxyWidget* proxySlider2 = addWidget(m_sliderVolOver);
        proxySlider2->setPos(204,569);
        proxySlider2->setZValue(20);
    }
    connect(m_sliderVolOver,&QSlider::valueChanged,this,&GameScene::slotVolSliderChange);
    applySliderStyle();

    // 飘字入场：本局 → 最佳 → 新纪录，依次浮上来
    animateTextIn(m_textCurScore, 246, 0);
    animateTextIn(m_textBestScore, 278, 90);
    animateTextIn(m_textStats, 312, 160);
    if(m_textNewRecord) animateTextIn(m_textNewRecord, 338, 230);
    animateTextIn(m_tipRestart, 372, 300);

    emit shakeRequested();                 // 轻微震屏
    update();
}

void GameScene::hideGameOverUi()
{
    destroyItem(this,m_gameOverImg);
    destroyItem(this,m_gameOverBg);
    destroyItem(this,m_textCurScore);
    destroyItem(this,m_textBestScore);
    destroyItem(this,m_textStats);
    destroyItem(this,m_textNewRecord);
    destroyItem(this,m_tipRestart);
    destroyButton(m_btnReStartOver);
    destroyButton(m_btnHelpOver);
    destroyButton(m_btnRankOver);
    destroyButton(m_btnShareOver);
    destroyButton(m_btnDiffOver);
    destroyButton(m_btnProfileOver);
    destroyButton(m_btnThemeOver);
    destroyButton(m_btnNightOver);
    destroyButton(m_btnVolOver);
    destroyButton(m_btnBgmOver);
    destroyProxyWidget(this, m_sliderVolOver);
    update();
}

// 结束保护期：锁住的时候提示“稍等一下”，解锁后恢复成“重新开始”
void GameScene::refreshRestartTip(bool ready)
{
    if(!m_tipRestart) return;
    m_tipRestart->setPlainText(ready ? QStringLiteral("按空格 / 点画面 重新开始")
                                     : QStringLiteral("稍等一下…"));
    m_tipRestart->setDefaultTextColor(ready ? QColor(Qt::white) : QColor(255,255,255,140));
    m_tipRestart->setPos((400-m_tipRestart->boundingRect().width())/2, 372);
}

// 结束页切了存档位之后，把“最佳”这一行的数字换成新档位的成绩
void GameScene::refreshGameOverBest(int best)
{
    if(!m_textBestScore) return;
    m_textBestScore->setPlainText(QString("最佳  %1").arg(best));
    m_textBestScore->setPos((400-m_textBestScore->boundingRect().width())/2, 282);
}

// ---------------------------------------------------------------- 倒计时
void GameScene::showCountdownUi(int seconds)
{
    const QString txt = (seconds > 0) ? QString::number(seconds) : QStringLiteral("开始！");

    QFont f;
    f.setPointSize(seconds > 0 ? 62 : 34);
    f.setBold(true);

    // 不要半透明底板：底板是个硬边矩形，看起来就像数字右边多了一条白线/方框
    if(!m_countText){
        m_countText = addText(QString());
        m_countText->setZValue(41);
    }
    if(!m_countShadow){
        m_countShadow = addText(QString());
        m_countShadow->setZValue(40);
    }

    m_countShadow->setFont(f);
    m_countShadow->setDefaultTextColor(QColor(0,0,0,110));
    m_countShadow->setPlainText(txt);

    m_countText->setFont(f);
    m_countText->setDefaultTextColor(Qt::white);
    m_countText->setPlainText(txt);

    const QRectF r = m_countText->boundingRect();
    const qreal cx = (400 - r.width())/2;
    const qreal cy = (600 - r.height())/2 - 70;
    m_countText->setPos(cx, cy);
    m_countShadow->setPos(cx + 3, cy + 4);

    m_countText->setOpacity(1.0);
    m_countShadow->setOpacity(1.0);
    m_countText->show();
    m_countShadow->show();
}

void GameScene::hideCountdownUi()
{
    if(m_countText) m_countText->hide();
    if(m_countShadow) m_countShadow->hide();
    update();
}

// ---------------------------------------------------------------- 帮助面板
void GameScene::showHelpPanel()
{
    hideHelpPanel();
    m_panelOpened = true;

    m_helpBg = new PanelBg(QRectF(26,66,348,468), QColor(11,22,34,255));   // 不透明深蓝底，避免透出下层控件
    m_helpBg->setZValue(30);
    addItem(m_helpBg);

    // 重新设计：只保留“怎么得分、怎么操作、开局规则”三类信息。
    // 快捷键用当前主题色高亮，一眼能扫到 P 暂停。
    const QString accentHex = accentOf(m_theme).name();
    const QString helpHtml = QStringLiteral(R"HTML(
<div style="font-family:'Microsoft YaHei'; color:#f4f8fc;">
  <div style="font-size:23pt; font-weight:700; color:%1;">玩法速览</div>
  <div style="font-size:12pt; margin-top:10px;">穿过一组管道得 <b>1 分</b>；<br>撞到管道或落地，本局结束。</div>
  <div style="font-size:11pt; margin-top:8px; color:%1;"><b>金币</b>计入存档；<b>蓝色护盾</b>免撞一次；<br><b>紫色时钟</b>减速 4 秒；连续过管有<b>连击成就</b>。</div>
  <div style="font-size:15pt; font-weight:700; margin-top:18px; color:%1;">常用操作</div>
  <table cellspacing="0" cellpadding="0" style="font-size:12pt; margin-top:8px;">
    <tr><td width="132"><b style="color:%1;">空格 / 点击</b></td><td>拍翅向上</td></tr>
    <tr><td><b style="color:%1;">P</b></td><td>暂停 / 继续</td></tr>
    <tr><td><b style="color:%1;">M</b></td><td>音效静音</td></tr>
    <tr><td><b style="color:%1;">F1</b></td><td>打开 / 关闭帮助</td></tr>
    <tr><td><b style="color:%1;">Esc</b></td><td>关闭面板 / 暂停 / 退出</td></tr>
  </table>
  <div style="font-size:11pt; margin-top:16px; color:#b9cbe0;">
    开局有 3 秒倒计时。<br>
    难度、主题、昼夜、存档和排行榜，<br>
    可在标题页或结束页设置。
  </div>
</div>)HTML").arg(accentHex);
    m_helpContent = addText(QString());
    m_helpContent->setHtml(helpHtml);
    m_helpContent->setTextWidth(316);          // 自动换行，避免文字溢出面板
    m_helpContent->setPos(42,78);
    m_helpContent->setZValue(31);

    m_btnHelpClose = createButton("关闭", 256, 486, 96, 32, 31);
    connect(m_btnHelpClose,&QPushButton::clicked,this,&GameScene::slotBtnClosePanel);
    update();
}

void GameScene::hideHelpPanel()
{
    destroyItem(this,m_helpBg);
    destroyItem(this,m_helpContent);
    destroyButton(m_btnHelpClose);
    m_panelOpened = false;
    update();
}

// ---------------------------------------------------------------- 排行榜（按难度分表）
// 整屏一页：左右各留 28 的边距，标题与底部按钮上下各留 40，
    // 表格三列用固定 x 逐行摆放，保证“上部（标题/难度/表头）”和“下部（按钮）”边线一致。
    // 底衬比 400x600 再外扩一圈，窗口比例不是 2:3 时两侧露出的天空也不会从边上漏出来。
void GameScene::showRankPanel()
{
    hideRankPanel();
    m_panelOpened = true;
    if(m_ctl) m_rankDiff = m_ctl->curDifficulty();

    m_rankBg = new PanelBg(QRectF(-20,-20,440,640), QColor(14,18,24,255));   // 整屏铺满（含窗口留白）
    m_rankBg->setZValue(30);
    addItem(m_rankBg);

    m_rankTitle = addText(QStringLiteral("排行榜"));
    QFont ft;ft.setPointSize(20);ft.setBold(true);
    m_rankTitle->setFont(ft);
    m_rankTitle->setDefaultTextColor(Qt::white);
    m_rankTitle->setPos(28,38);
    m_rankTitle->setZValue(31);

    m_rankSub = addText(QString());
    QFont fs;fs.setPointSize(11);
    m_rankSub->setFont(fs);
    m_rankSub->setDefaultTextColor(QColor(178,194,204));
    m_rankSub->setPos(28,76);
    m_rankSub->setZValue(31);

    // 难度切换：三枚等宽按钮，左右边距都是 28（28 | 144 | 260，右端 372）
    m_btnRankEasy = createButton("简单", 28, 110, 112, 34, 31);
    connect(m_btnRankEasy,&QPushButton::clicked,this,&GameScene::slotRankDiffEasy);
    m_btnRankNormal = createButton("普通", 144, 110, 112, 34, 31);
    connect(m_btnRankNormal,&QPushButton::clicked,this,&GameScene::slotRankDiffNormal);
    m_btnRankHard = createButton("困难", 260, 110, 112, 34, 31);
    connect(m_btnRankHard,&QPushButton::clicked,this,&GameScene::slotRankDiffHard);

    // 底部两个按钮：同样 28 起、372 止，中间 24 的缝
    m_btnRankClear = createButton("清空记录", 28, 522, 160, 38, 31);
    connect(m_btnRankClear,&QPushButton::clicked,this,&GameScene::slotRankClear);

    m_btnRankClose = createButton("关闭", 212, 522, 160, 38, 31);
    connect(m_btnRankClose,&QPushButton::clicked,this,&GameScene::slotBtnClosePanel);

    refreshRankContent();
    applyThemeStyle();      // 让当前难度的按钮高亮
    update();
}

void GameScene::clearRankRows()
{
    for(QGraphicsItem* it : m_rankRows){
        removeItem(it);
        delete it;
    }
    m_rankRows.clear();
}

void GameScene::refreshRankContent()
{
    clearRankRows();

    const Difficulty d = m_rankDiff;
    const QString who = m_ctl ? m_ctl->cfg().curP().name : QStringLiteral("玩家");
    if(m_rankSub)
        m_rankSub->setPlainText(QString("%1 · 存档 %2").arg(diffName(static_cast<int>(d)), who));

    // 三列固定 x：名次 / 分数 / 日期，每行单独摆，列与列严格竖直对齐
    const qreal kRankX  = 28;
    const qreal kScoreX = 110;
    const qreal kDateX  = 206;
    const qreal kHeadY  = 156;
    const qreal kRowY0  = 188;
    const qreal kRowStep = 28;

    QFont fh;fh.setPointSize(11);fh.setBold(true);
    QFont fr;fr.setPointSize(11);
    fr.setFamily(QStringLiteral("Consolas"));       // 数字等宽，多个位数也不会把列挤歪
    fr.setStyleHint(QFont::Monospace);

    const QColor cHead(158,176,186);
    const QColor cCell(255,255,255);
    const QColor cDim(148,164,174);

    auto addCell = [&](const QString& txt, qreal x, qreal y, const QFont& f, const QColor& c){
        QGraphicsTextItem* it = addText(txt);
        it->setFont(f);
        it->setDefaultTextColor(c);
        it->setPos(x, y);
        it->setZValue(31);
        m_rankRows.append(it);
    };

    addCell(QStringLiteral("名次"), kRankX,  kHeadY, fh, cHead);
    addCell(QStringLiteral("分数"), kScoreX, kHeadY, fh, cHead);
    addCell(QStringLiteral("日期"), kDateX,  kHeadY, fh, cHead);

    // 表头下的细分隔线，横跨 28 → 372，和按钮两边对齐
    {
        QGraphicsRectItem* line = addRect(0, 0, 344, 1, QPen(Qt::NoPen), QColor(255,255,255,45));
        line->setPos(kRankX, kHeadY + 30);
        line->setZValue(31);
        m_rankRows.append(line);
    }

    QList<ScoreRecord> list;
    if(m_ctl) list = GameConfigMgr::recordsOfDiff(m_ctl->cfg(), d);
    std::stable_sort(list.begin(),list.end(),[](const ScoreRecord& a,const ScoreRecord& b){
        return a.score > b.score;
    });

    if(list.isEmpty()){
        addCell(QString("还没有「%1」难度的记录").arg(diffName(static_cast<int>(d))), kRankX, kRowY0 + 6, fr, cDim);
        addCell(QStringLiteral("先玩一局，成绩会自动排进来"), kRankX, kRowY0 + 38, fr, cDim);
        return;
    }

    const int n = qMin(10, static_cast<int>(list.size()));
    for(int i=0;i<n;++i){
        const ScoreRecord& r = list[i];
        const qreal y = kRowY0 + i * kRowStep;
        addCell(QString::number(i + 1),      kRankX,  y, fr, cCell);
        addCell(QString("%1 分").arg(r.score), kScoreX, y, fr, cCell);
        addCell(r.date,                       kDateX,  y, fr, cCell);
    }

    // 页脚说明，和表格左边界对齐
    addCell(QString("共 %1 条记录%2").arg(list.size())
                .arg(list.size() > n ? QString("，只显示前 %1").arg(n) : QString()),
            kRankX, 474, fr, cDim);
}

void GameScene::hideRankPanel()
{
    clearRankRows();
    destroyItem(this,m_rankBg);
    destroyItem(this,m_rankTitle);
    destroyItem(this,m_rankSub);
    destroyButton(m_btnRankClose);
    destroyButton(m_btnRankEasy);
    destroyButton(m_btnRankNormal);
    destroyButton(m_btnRankHard);
    destroyButton(m_btnRankClear);
    m_panelOpened = false;
    update();
}

// ---------------------------------------------------------------- 分享图
bool GameScene::makeShareCard(int curScore, int best, Difficulty diff, bool isNewRecord)
{
    if(m_panelOpened) return false;         // 面板打开时不生成成绩海报

    // 生成一张独立的 600×840 竖版成绩海报：不是把带按钮的窗口截图直接复制，
    // 而是重新绘制成适合保存/转发的分享卡片（同时复制到系统剪贴板）。
    const int W = 600;
    const int H = 840;
    QImage img(W, H, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);

    QPainter p(&img);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const QColor accent = accentOf(m_theme);

    // 背景：深蓝渐变 + 与当前主题同色的柔光圆。
    QLinearGradient bg(0, 0, W, H);
    bg.setColorAt(0.0, QColor("#071827"));
    bg.setColorAt(0.55, m_night ? QColor("#0b1e38") : QColor("#10354d"));
    bg.setColorAt(1.0, QColor("#081827"));
    p.fillRect(0, 0, W, H, bg);

    p.setPen(Qt::NoPen);
    QColor halo = accent;
    halo.setAlpha(38);
    p.setBrush(halo);
    p.drawEllipse(QPointF(530, 80), 210, 210);
    halo = accent.lighter(135);
    halo.setAlpha(22);
    p.setBrush(halo);
    p.drawEllipse(QPointF(40, 770), 250, 250);
    halo.setAlpha(110);
    p.setBrush(halo);
    for(const QPointF& s : {QPointF(82,174), QPointF(528,228), QPointF(508,706), QPointF(72,628)})
        p.drawEllipse(s, 3.2, 3.2);

    // 顶部品牌。
    QFont fBrand("Arial", 30, QFont::Black);
    p.setFont(fBrand);
    p.setPen(Qt::white);
    p.drawText(QRectF(48, 42, 300, 48), Qt::AlignLeft | Qt::AlignVCenter, "FLYBIRD");
    QFont fTag("Microsoft YaHei");
    fTag.setPixelSize(18);
    p.setFont(fTag);
    p.setPen(accent.lighter(155));
    p.drawText(QRectF(320, 42, 232, 48), Qt::AlignRight | Qt::AlignVCenter,
               QStringLiteral("飞行成绩单"));

    // 中央成绩卡片。
    const QRectF card(46, 150, W - 92, 520);
    QPainterPath cardPath;
    cardPath.addRoundedRect(card, 34, 34);
    p.setBrush(QColor(255, 255, 255, 22));
    QColor cardBorder = accent;
    cardBorder.setAlpha(190);
    p.setPen(QPen(cardBorder, 2.0));
    p.drawPath(cardPath);

    QFont fLabel("Microsoft YaHei");
    fLabel.setPixelSize(24);
    p.setFont(fLabel);
    p.setPen(QColor("#bfd4e6"));
    p.drawText(QRectF(card.left(), 194, card.width(), 36),
               Qt::AlignHCenter | Qt::AlignVCenter, QStringLiteral("本 局 得 分"));

    QFont fScore("Arial", 120, QFont::Black);
    p.setFont(fScore);
    p.setPen(accent.lighter(150));
    p.drawText(QRectF(card.left(), 238, card.width(), 150),
               Qt::AlignHCenter | Qt::AlignVCenter, QString::number(curScore));

    if(isNewRecord){
        const QRectF badge(174, 388, 252, 40);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#FFD54F"));
        p.drawRoundedRect(badge, 20, 20);
        QFont fRecord("Microsoft YaHei");
        fRecord.setPixelSize(20);
        fRecord.setBold(true);
        p.setFont(fRecord);
        p.setPen(QColor("#10263a"));
        p.drawText(badge, Qt::AlignCenter, QStringLiteral("NEW RECORD · 新纪录"));
    }

    QColor line = accent;
    line.setAlpha(80);
    p.setPen(QPen(line, 1.5));
    p.drawLine(QPointF(82, 452), QPointF(518, 452));

    // 两列：最佳成绩 / 当前难度。
    QFont fStatLabel("Microsoft YaHei");
    fStatLabel.setPixelSize(19);
    p.setFont(fStatLabel);
    p.setPen(QColor("#a9c1d6"));
    p.drawText(QRectF(80, 478, 205, 32), Qt::AlignHCenter | Qt::AlignVCenter,
               QStringLiteral("最佳成绩"));
    p.drawText(QRectF(315, 478, 205, 32), Qt::AlignHCenter | Qt::AlignVCenter,
               QStringLiteral("当前难度"));

    QFont fStatValue("Arial", 44, QFont::Bold);
    p.setFont(fStatValue);
    p.setPen(Qt::white);
    p.drawText(QRectF(80, 516, 205, 62), Qt::AlignHCenter | Qt::AlignVCenter,
               QString::number(best));
    QFont fDiff("Microsoft YaHei");
    fDiff.setPixelSize(38);
    fDiff.setBold(true);
    p.setFont(fDiff);
    p.setPen(accent.lighter(155));
    p.drawText(QRectF(315, 516, 205, 62), Qt::AlignHCenter | Qt::AlignVCenter,
               diffName(static_cast<int>(diff)));

    QColor divider = accent;
    divider.setAlpha(70);
    p.setPen(QPen(divider, 1.2));
    p.drawLine(QPointF(300, 486), QPointF(300, 582));

    // 页脚：主题、日期与产品落款。
    QFont fFoot("Microsoft YaHei");
    fFoot.setPixelSize(19);
    p.setFont(fFoot);
    p.setPen(QColor("#a9c1d6"));
    p.drawText(QRectF(0, 704, W, 30), Qt::AlignCenter,
               QStringLiteral("主题：%1  ·  %2").arg(Skin::name(m_theme),
                                                   m_night ? QStringLiteral("夜晚") : QStringLiteral("白天")));
    p.setPen(accent.lighter(150));
    p.drawText(QRectF(0, 744, W, 30), Qt::AlignCenter,
               QDateTime::currentDateTime().toString("yyyy-MM-dd"));
    QFont fFoot2("Microsoft YaHei");
    fFoot2.setPixelSize(16);
    p.setFont(fFoot2);
    p.setPen(QColor("#7793aa"));
    p.drawText(QRectF(0, 796, W, 26), Qt::AlignCenter,
               QStringLiteral("— 桌面 FlyBird · 凤凰牌小鸟 —"));
    p.end();

    if(!GameConfigMgr::ensureDataDir()) return false;
    const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz");
    const QString path = GameConfigMgr::dataRoot() + QStringLiteral("/share/FlyBird_score_%1.png").arg(stamp);
    if(!img.save(path, "PNG")) return false;
    if(QClipboard* cb = QApplication::clipboard()){
        cb->setImage(img);                  // 关闭程序后仍可直接粘贴到聊天/文档
    }
    return true;
}

// ---------------------------------------------------------------- 事件与槽
void GameScene::keyPressEvent(QKeyEvent *event)
{
    int key = event->key();
    if(m_panelOpened){
        // F1 与 Esc 都能关闭面板，与帮助面板中的快捷键说明保持一致
        if(key == Qt::Key_Escape || key == Qt::Key_F1){
            hideHelpPanel();
            hideRankPanel();
            if(m_ctl) m_ctl->refreshAfterPanelClosed();
        }
        event->accept();
        return;
    }
    if(m_ctl) m_ctl->onKeyPress(key);
    QGraphicsScene::keyPressEvent(event);
}

void GameScene::slotBtnStart(){ if(m_ctl)m_ctl->btnStartGame(); }
void GameScene::slotBtnHelp(){ showHelpPanel(); if(m_ctl)m_ctl->onHelpOpen(); }
void GameScene::slotBtnRank(){ if(m_ctl)m_ctl->onHelpOpen(); showRankPanel(); }
void GameScene::slotBtnPause(){ if(m_ctl)m_ctl->togglePause(); }
void GameScene::slotBtnContinue(){ if(m_ctl)m_ctl->togglePause(); }
void GameScene::slotBtnReStart(){ if(m_ctl)m_ctl->btnRestartGame(); }
void GameScene::slotBtnShare(){
    bool ok = false;
    if(m_ctl){
        ScoreCounter* sc = m_ctl->getScoreCounter();
        if(sc) ok = makeShareCard(sc->getRoundScore(), m_ctl->cfg().highScore(),
                                  m_ctl->curDifficulty(), m_ctl->isLastRoundNewRecord());
    }
    // 按钮本身就是 QTimer::singleShot 的上下文：如果玩家很快重开导致
    // 结束页按钮被销毁，这个定时器会自动取消，不会访问野指针。
    QPointer<QPushButton> btn = m_btnShareOver;
    if(btn){
        btn->setText(ok ? QStringLiteral("已保存并复制") : QStringLiteral("生成失败"));
        QTimer::singleShot(1800, btn, [btn](){
            if(btn) btn->setText(QStringLiteral("分享成绩"));
        });
    }
}
void GameScene::slotBtnClosePanel(){
    hideHelpPanel();
    hideRankPanel();
    if(m_ctl) m_ctl->refreshAfterPanelClosed();
}
void GameScene::slotVolMuteToggle(){
    if(m_ctl) m_ctl->toggleMute();
    const QString txt = AudioManager::instance()->isMuted() ? "音效：关" : "音效：开";
    if(m_btnVolToggleTitle) m_btnVolToggleTitle->setText(txt);
    if(m_btnVolOver)        m_btnVolOver->setText(txt);
}
void GameScene::slotVolSliderChange(int v){ if(m_ctl)m_ctl->setVolume(v); }

void GameScene::slotBgmToggle(){
    if(m_ctl) m_ctl->toggleBgm();      // 控制器会把开关写进 config
    refreshBgmLabel();
}

void GameScene::refreshBgmLabel(){
    const QString txt = AudioManager::instance()->isBgmOn() ? "音乐：开" : "音乐：关";
    if(m_btnBgmTitle) m_btnBgmTitle->setText(txt);
    if(m_btnBgmOver)  m_btnBgmOver->setText(txt);
}
void GameScene::slotDiffChange(int /*idx*/){ if(m_ctl)m_ctl->cycleDifficulty(); }
void GameScene::slotThemeChange(){ if(m_ctl)m_ctl->cycleTheme(); }
void GameScene::slotNightToggle(){ if(m_ctl)m_ctl->toggleNight(); }
void GameScene::slotProfileChange(){ if(m_ctl)m_ctl->cycleProfile(); }

void GameScene::slotRankDiffEasy(){
    m_rankDiff = DIFF_EASY; refreshRankContent(); applyThemeStyle();
}
void GameScene::slotRankDiffNormal(){
    m_rankDiff = DIFF_NORMAL; refreshRankContent(); applyThemeStyle();
}
void GameScene::slotRankDiffHard(){
    m_rankDiff = DIFF_HARD; refreshRankContent(); applyThemeStyle();
}
void GameScene::slotRankClear(){
    if(!m_ctl) return;
    m_ctl->clearRecords(static_cast<int>(m_rankDiff));
    refreshRankContent();
    refreshBestLabel(m_ctl->cfg().highScore());
    applyThemeStyle();
}
