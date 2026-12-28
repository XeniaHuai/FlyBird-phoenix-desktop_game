#ifndef GAMESCENE_H
#define GAMESCENE_H

#include <QGraphicsScene>
#include <QGraphicsPixmapItem>
#include <QGraphicsTextItem>
#include <QGraphicsRectItem>
#include <QKeyEvent>
#include <QImage>
#include <QMimeData>
#include <QClipboard>
#include <QPushButton>
#include <QSlider>
#include <QList>
#include <QPixmap>
#include "bird.h"
#include "gameconfig.h"
#include "fx.h"

class GameController;

class GameScene : public QGraphicsScene
{
    Q_OBJECT
public:
    explicit GameScene(QObject *parent = nullptr);
    ~GameScene()override;
    void bindController(GameController* ctl);
    void initScene();
    void resetSceneFull();

    void setSkin(int theme, bool night);      // 换皮肤 / 切昼夜（背景、鸟、管道、按钮配色一起换）

    void showTitleUi(int bestScore, Difficulty curDiff, int totalCoins = 0);
    void hideTitleUi();
    void showPauseUi();
    void hidePauseUi();
    void showGameOverUi(int curScore, int best, bool isNewRecord, Difficulty curDiff,
                        int coins = 0, int maxCombo = 0);
    void hideGameOverUi();
    void showCountdownUi(int seconds);        // 3/2/1/0（0 表示“开始！”）
    void hideCountdownUi();

    void refreshDifficultyLabel(Difficulty d);
    void refreshThemeLabel(int theme, bool night);
    void refreshProfileLabel(const QString& name);
    void refreshBestLabel(int best);
    void refreshTotalCoins(int coins);
    void refreshGameOverBest(int best);       // 结束页换档位后刷新“最佳”那一行
    void refreshRestartTip(bool ready);        // 结束保护期结束前后换提示语
    void refreshBgmLabel();                    // 背景音乐开关文字（标题页/结束页两处同步）

    void showHelpPanel();
    void hideHelpPanel();
    void showRankPanel();
    void hideRankPanel();
    void refreshRankContent();                // 切换难度/清空记录后刷新排行榜内容
    void showPauseHud();                      // 游戏进行中常驻的“暂停 P”按钮
    void hidePauseHud();

    bool makeShareCard(int curScore,int best,Difficulty diff,bool isNewRecord);

    FxItem* fx() const { return m_fx; }
    void scrollBackground(qreal dx) { m_bgScroll += dx; update(); }
    void setAutoScroll(bool on) { m_autoScroll = on; }
    void advanceFx(qreal dtMs);
    void refreshHud(int coins, int combo, int best, const QString &buff);
    void hideHud();

signals:
    void shakeRequested();                    // 结束时的轻微震屏，由 View 执行

protected:
    void drawBackground(QPainter *painter, const QRectF &rect) override;
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void slotBtnStart();
    void slotBtnHelp();
    void slotBtnRank();
    void slotBtnPause();
    void slotBtnContinue();
    void slotBtnReStart();
    void slotBtnShare();
    void slotBtnClosePanel();
    void slotVolMuteToggle();
    void slotBgmToggle();
    void slotVolSliderChange(int v);
    void slotDiffChange(int idx);
    void slotThemeChange();
    void slotNightToggle();
    void slotProfileChange();
    void slotRankDiffEasy();
    void slotRankDiffNormal();
    void slotRankDiffHard();
    void slotRankClear();

private:
    // 统一的控件创建入口：固定尺寸 + 不让按钮抢键盘焦点
    QPushButton* createButton(const QString& text, qreal x, qreal y,
                              qreal w = 90, qreal h = 34, qreal z = 20);
    void destroyButton(QPushButton*& w);       // 删按钮时要从 m_allButtons 里摘掉，否则换主题会访问野指针

    QString btnStyle() const;                 // 普通按钮样式（跟随主题色）
    QString btnStyleAccent() const;           // 选中态样式
    void applyThemeStyle();                   // 把所有控件重新刷一遍配色
    void applySliderStyle();

    void animateTextIn(QGraphicsTextItem* item, qreal finalY, int delayMs);
    qreal rankPanelTop() const { return 70; }

    GameController* m_ctl = nullptr;

    // ---- 皮肤 ----
    int m_theme = 1;
    bool m_night = false;
    QPixmap m_sky;                            // 已按 400x600 裁好的天空图
    QPixmap m_scaledSky;                      // 按当前视口尺寸缓存的缩放背景
    QRectF m_scaledSkyArea;                   // m_scaledSky 对应的绘制区域
    qreal m_bgScroll = 0;                     // 背景视差滚动累计位移
    bool m_autoScroll = true;                 // 标题/结束页自动缓慢滚动
    int m_totalCoins = 0;                     // 标题页显示的累计金币
    int m_bestScore = 0;
    FxItem* m_fx = nullptr;                   // 粒子/飘字/横幅特效层
    QTimer* m_fxTimer = nullptr;              // 特效与背景动画驱动

    // ---- 游戏内 HUD ----
    QGraphicsTextItem* m_hudInfo = nullptr;   // 金币 / 连击 / 道具状态
    QGraphicsTextItem* m_hudBest = nullptr;   // 最佳分

    // ---- 标题界面 ----
    QGraphicsTextItem* m_titleText= nullptr;
    QGraphicsTextItem* m_bestText= nullptr;
    QGraphicsTextItem* m_tipSpace= nullptr;
    QPushButton* m_btnStart= nullptr;
    QPushButton* m_btnHelpTitle= nullptr;
    QPushButton* m_btnRankTitle= nullptr;
    QPushButton* m_btnDiffSel= nullptr;
    QPushButton* m_btnTheme= nullptr;
    QPushButton* m_btnNight= nullptr;
    QPushButton* m_btnProfile= nullptr;
    QPushButton* m_btnVolToggleTitle= nullptr;
    QPushButton* m_btnBgmTitle= nullptr;         // 标题页“音乐：开/关”
    QSlider* m_sliderVolTitle= nullptr;

    // ---- 暂停界面 ----
    QGraphicsRectItem* m_pauseMask= nullptr;
    QGraphicsTextItem* m_pauseText= nullptr;
    QPushButton* m_btnContinue= nullptr;
    QPushButton* m_btnHelpPause= nullptr;

    // ---- 结束界面 ----
    QGraphicsPixmapItem* m_gameOverImg= nullptr;
    QGraphicsRectItem*  m_gameOverBg = nullptr;
    QGraphicsTextItem* m_textCurScore= nullptr;
    QGraphicsTextItem* m_textBestScore= nullptr;
    QGraphicsTextItem* m_textStats= nullptr;
    QGraphicsTextItem* m_textNewRecord= nullptr;
    QGraphicsTextItem* m_tipRestart= nullptr;
    QPushButton* m_btnReStartOver= nullptr;
    QPushButton* m_btnHelpOver= nullptr;         // 结束页也提供同一份帮助
    QPushButton* m_btnRankOver= nullptr;
    QPushButton* m_btnShareOver= nullptr;
    QPushButton* m_btnDiffOver= nullptr;
    QPushButton* m_btnProfileOver= nullptr;      // 结束页“换玩家”
    QPushButton* m_btnThemeOver= nullptr;        // 结束页“主题”
    QPushButton* m_btnNightOver= nullptr;        // 结束页“白天/夜晚”
    QPushButton* m_btnVolOver= nullptr;          // 结束页“音效开关”
    QPushButton* m_btnBgmOver= nullptr;          // 结束页“音乐开关”
    QSlider*     m_sliderVolOver= nullptr;       // 结束页音量滑块

    // ---- 开局倒计时 ----
    QGraphicsTextItem* m_countText= nullptr;
    QGraphicsTextItem* m_countShadow= nullptr;   // 倒计时数字的投影，避免浅色天空上看不清
    QPushButton* m_btnPauseHud= nullptr;         // 游戏中左上角的暂停按钮，让玩家不用打开帮助也知道 P

    // ---- 帮助面板 ----
    QGraphicsRectItem* m_helpBg= nullptr;
    QGraphicsTextItem* m_helpContent= nullptr;
    QPushButton* m_btnHelpClose= nullptr;

    // ---- 排行榜面板 ----
    QGraphicsRectItem* m_rankBg= nullptr;
    QGraphicsTextItem* m_rankTitle= nullptr;
    QGraphicsTextItem* m_rankSub= nullptr;       // “普通 · 存档 玩家1”
    QList<QGraphicsItem*> m_rankRows;            // 表头 + 每条记录 + 页脚，刷新时整体重建
    QPushButton* m_btnRankClose= nullptr;
    QPushButton* m_btnRankEasy= nullptr;
    QPushButton* m_btnRankNormal= nullptr;
    QPushButton* m_btnRankHard= nullptr;
    QPushButton* m_btnRankClear= nullptr;
    Difficulty m_rankDiff = DIFF_NORMAL;      // 排行榜当前查看的难度

    void clearRankRows();                     // 清掉上一版的行图元

    QList<QPushButton*> m_allButtons;         // 统一换配色用
    bool m_panelOpened = false;
};

#endif // GAMESCENE_H
