#ifndef GAMECONTROLLER_H
#define GAMECONTROLLER_H

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QTimer>
#include "gameconfig.h"
#include "bird.h"
#include "pipe.h"
#include "pickup.h"
#include "scorecounter.h"

class GameScene;  //前置声明，不要include gamescene.h

enum GameState{
    STATE_TITLE,
    STATE_COUNTDOWN,   // 开局 3 秒倒计时，期间不能操作，物理和管道都不动
    STATE_PLAYING,
    STATE_PAUSE,
    STATE_GAMEOVER
};

class GameController : public QObject
{
    Q_OBJECT
public:
    explicit GameController(QObject *parent = nullptr);
    ~GameController()override;
    void bindScene(GameScene* s);
    void bindBird(Bird* b);
    void bindScoreCounter(ScoreCounter* sc);
    ScoreCounter* getScoreCounter(){return m_scoreCounter;}

    const GameConfig& cfg() const { return m_cfg; }
    Difficulty curDifficulty() const { return m_cfg.diff; }
    bool isLastRoundNewRecord() const { return m_lastRoundNewRecord; }

    void init();
    void onKeyPress(int key);
    void btnStartGame();
    void btnRestartGame();
    void togglePause();
    void onHelpOpen();
    void refreshAfterPanelClosed();   // 关闭帮助/排行榜后，按当前状态恢复界面
    void toggleMute();
    void toggleBgm();                 // 背景音乐开/关（和音效静音互不影响）
    void setVolume(int v);
    void cycleDifficulty();
    void cycleTheme();                // 下一套皮肤
    void toggleNight();               // 白天/夜晚
    void cycleProfile();              // 换存档位
    void clearRecords(int diff);      // diff<0 清空当前档位全部成绩

private slots:
    void gameTick();
    void countTick();
    void advanceOneStep();            // 单个固定步长的逻辑更新

private:
    void enterTitle();
    void enterPlaying();
    void beginPlay();      // 倒计时结束后真正开始跑物理
    void enterPause();
    void leavePause();
    void enterGameOver();

    void applySkin();      // 把 cfg 里的主题/昼夜同步到鸟、管道、场景
    void recomputeHighScore();

    void spawnPipe();
    void spawnPickups(const PipePair *pp);
    void updatePickups(qreal speed, qreal dtMs);
    void checkPickups();
    void grantPower(Pickup::Type type);
    void clearPickups();
    void resetRoundBonuses();
    void updateHud();
    bool checkCollision();
    void checkScore();
    void resetGameLogic();

    GameState m_state;
    GameScene* m_scene;
    Bird* m_bird;
    ScoreCounter* m_scoreCounter;
    GameConfig m_cfg;
    GameParam m_param;

    static constexpr double kStepMs = 1000.0 / 60.0;  // 固定物理步长(ms)，与原有 16ms 手感一致

    QTimer* m_frameTimer;
    QTimer* m_countTimer;      // 开局倒计时
    QTimer* m_beginPlayTimer;  // "开始！"显示后的延迟开跑，可随面板暂停/取消
    QTimer* m_gameOverSoundTimer;
    QTimer* m_restartUnlockTimer;
    QElapsedTimer m_stepClock;
    double m_stepAccum = 0;    // 累加真实经过时间，使物理速度与刷新率解耦
    int m_countLeft;           // 剩余秒数
    bool m_countPaused;        // 倒计时中打开帮助/排行榜时暂停计时
    bool m_restartLocked = false;  // 结束后的短暂保护期，防止误按空格直接开下一把
    bool m_lastRoundNewRecord = false;  // 最近一局是否刷新最佳，供分享海报显示 NEW RECORD
    QList<PipePair*> m_pipeList;
    QList<Pickup*> m_pickups;

    // ---- 体验升级：金币 / 道具 / 连击 / 渐进难度 ----
    int m_roundCoins = 0;
    int m_combo = 0;
    int m_maxCombo = 0;
    int m_shield = 0;              // 护盾层数（0/1）
    qreal m_slowLeft = 0;          // 慢动作剩余毫秒
    qreal m_invincibleLeft = 0;    // 护盾破碎后的无敌毫秒
    bool m_recordAnnounced = false;
};

#endif // GAMECONTROLLER_H
