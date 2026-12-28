#include "gamecontroller.h"
#include "gamescene.h"
#include "audiomanager.h"

#include <QApplication>
#include <QDebug>
#include <QRandomGenerator>
#include <QtMath>
#include "fx.h"

GameController::GameController(QObject *parent)
    :QObject(parent),m_state(STATE_TITLE),m_scene(nullptr),m_bird(nullptr),
     m_scoreCounter(nullptr),m_frameTimer(nullptr),m_countTimer(nullptr),
     m_beginPlayTimer(nullptr),m_gameOverSoundTimer(nullptr),m_restartUnlockTimer(nullptr),
     m_countLeft(3),m_countPaused(false)
{
    m_frameTimer = new QTimer(this);
    m_frameTimer->setInterval(16); // 约 60Hz 驱动，内部按 kStepMs 固定步长推进物理
    connect(m_frameTimer,&QTimer::timeout,this,&GameController::gameTick);

    m_countTimer = new QTimer(this);
    m_countTimer->setInterval(1000);
    connect(m_countTimer,&QTimer::timeout,this,&GameController::countTick);

    m_beginPlayTimer = new QTimer(this);
    m_beginPlayTimer->setSingleShot(true);
    m_beginPlayTimer->setInterval(450);
    connect(m_beginPlayTimer,&QTimer::timeout,this,&GameController::beginPlay);

    m_gameOverSoundTimer = new QTimer(this);
    m_gameOverSoundTimer->setSingleShot(true);
    m_gameOverSoundTimer->setInterval(260);
    connect(m_gameOverSoundTimer,&QTimer::timeout,this,[](){
        AudioManager::instance()->playPoint();
    });

    m_restartUnlockTimer = new QTimer(this);
    m_restartUnlockTimer->setSingleShot(true);
    m_restartUnlockTimer->setInterval(900);
    connect(m_restartUnlockTimer,&QTimer::timeout,this,[this](){
        m_restartLocked = false;
        if(m_scene) m_scene->refreshRestartTip(true);
    });
}

GameController::~GameController()
{
    // 先停所有定时器，避免析构过程中仍有回调访问已释放对象
    m_frameTimer->stop();
    m_countTimer->stop();
    m_beginPlayTimer->stop();
    m_gameOverSoundTimer->stop();
    m_restartUnlockTimer->stop();
    for(PipePair* p : m_pipeList){
        if(m_scene) m_scene->removeItem(p);
        delete p;
    }
    m_pipeList.clear();
    clearPickups();
}

void GameController::bindScene(GameScene *s)
{
    m_scene = s;
}

void GameController::bindBird(Bird *b)
{
    m_bird = b;
}

void GameController::bindScoreCounter(ScoreCounter *sc)
{
    m_scoreCounter = sc;
}

void GameController::init()
{
    m_cfg = GameConfigMgr::loadConfig();
    m_param = GameConfigMgr::getParamByDiff(m_cfg.diff);

    // 音效对象全部采用“首次播放时才创建”的懒加载，避免启动阶段初始化多媒体崩溃
    AudioManager::instance()->setVolume(m_cfg.volume);
    AudioManager::instance()->setMute(m_cfg.mute);
    AudioManager::instance()->setBgmOn(m_cfg.bgmOn);
    AudioManager::instance()->startBgm();      // 背景音乐：内嵌 qrc，不需要外部音频文件

    if(m_bird) m_bird->setTheme(m_cfg.theme);
    PipePair::setGlobalTheme(m_cfg.theme);

    // 把第一局才会首次触发的耗时初始化提前到标题页空闲完成：
    // 管道切片、三帧鸟轮廓已在上面同步预热；音效解码器放到事件循环首轮静音预热。
    PipePair::preloadSprites();
    QTimer::singleShot(0, this, [](){
        AudioManager::instance()->warmUp();
    });

    if(m_scoreCounter){
        m_scoreCounter->setHighScore(m_cfg.highScore());
        m_scoreCounter->attachToScene(m_scene);
    }
    if(m_scene){
        m_scene->initScene();
    }
    enterTitle();
}

// 把当前主题 / 昼夜同步到鸟、管道和场景
void GameController::applySkin()
{
    if(m_bird) m_bird->setTheme(m_cfg.theme);
    PipePair::setGlobalTheme(m_cfg.theme);
    for(PipePair* p : m_pipeList) p->update();
    if(m_scene) m_scene->setSkin(m_cfg.theme, m_cfg.night);
}

void GameController::enterTitle()
{
    m_state = STATE_TITLE;
    m_frameTimer->stop();
    m_countTimer->stop();
    m_beginPlayTimer->stop();
    m_gameOverSoundTimer->stop();
    m_restartUnlockTimer->stop();
    m_stepAccum = 0;
    m_restartLocked = false;
    resetGameLogic();
    if(m_scoreCounter) m_scoreCounter->setUiVisible(false);   // 标题界面不显示分数
    if(m_scene){
        m_scene->setAutoScroll(true);
        m_scene->hideCountdownUi();
        m_scene->hidePauseHud();
        m_scene->resetSceneFull();
        m_scene->showTitleUi(m_cfg.highScore(), m_cfg.diff, m_cfg.curP().coins);
    }
}

void GameController::enterPlaying()
{
    // 先进倒计时状态：棋盘摆好但物理和管道都停着，给玩家 3 秒反应时间
    m_state = STATE_COUNTDOWN;
    if(m_scene){
        m_scene->hideTitleUi();
        m_scene->hidePauseUi();
        m_scene->hideGameOverUi();
        m_scene->hideHelpPanel();
        m_scene->hideRankPanel();
        m_scene->hidePauseHud();          // 倒计时期间不能暂停，HUD按钮等真正开始再出现
    }
    resetGameLogic();
    if(m_scene){
        m_scene->setAutoScroll(false);
        if(m_scene->fx()) m_scene->fx()->clear();
    }
    if(m_scoreCounter) m_scoreCounter->setUiVisible(true);    // 游戏中显示分数

    // 统一清理上一局残留的定时器，避免重开/结束提示音或解锁回调串到新局
    m_frameTimer->stop();
    m_countTimer->stop();
    m_beginPlayTimer->stop();
    m_gameOverSoundTimer->stop();
    m_restartUnlockTimer->stop();
    m_stepAccum = 0;
    m_countPaused = false;
    m_restartLocked = false;
    m_countLeft = 3;
    if(m_scene) m_scene->showCountdownUi(m_countLeft);
    m_countTimer->start();
}

void GameController::countTick()
{
    if(m_state != STATE_COUNTDOWN || m_countPaused){
        m_countTimer->stop();
        return;
    }
    --m_countLeft;
    if(m_countLeft > 0){
        if(m_scene) m_scene->showCountdownUi(m_countLeft);
    }else{
        // 显示“开始！”后立刻放开操作；用成员定时器，便于面板打开时暂停
        m_countTimer->stop();
        if(m_scene) m_scene->showCountdownUi(0);
        m_beginPlayTimer->start();
    }
}

void GameController::beginPlay()
{
    if(m_state != STATE_COUNTDOWN || m_countPaused) return;
    m_state = STATE_PLAYING;
    if(m_scene) m_scene->hideCountdownUi();
    if(m_scene) m_scene->showPauseHud();
    updateHud();
    m_stepAccum = 0;
    m_stepClock.start();
    m_frameTimer->start();
}

void GameController::enterPause()
{
    if(m_state != STATE_PLAYING) return;
    m_state = STATE_PAUSE;
    m_frameTimer->stop();
    m_stepAccum = 0;
    if(m_scene) m_scene->hidePauseHud();
    if(m_scene) m_scene->showPauseUi();
}

void GameController::leavePause()
{
    if(m_state != STATE_PAUSE) return;
    m_state = STATE_PLAYING;
    if(m_scene) m_scene->hidePauseUi();
    if(m_scene) m_scene->showPauseHud();
    updateHud();
    m_stepAccum = 0;
    m_stepClock.start();
    m_frameTimer->start();
}

void GameController::enterGameOver()
{
    m_state = STATE_GAMEOVER;
    m_frameTimer->stop();
    m_stepAccum = 0;
    if(m_scene) m_scene->hidePauseHud();

    int cur = m_scoreCounter ? m_scoreCounter->getRoundScore() : 0;
    bool newRec = false;
    if(cur > m_cfg.curP().highScore){
        m_cfg.curP().highScore = cur;
        newRec = true;
        if(m_scoreCounter) m_scoreCounter->setHighScore(m_cfg.highScore());
    }
    m_lastRoundNewRecord = newRec;
    m_cfg.curP().coins += m_roundCoins;
    GameConfigMgr::appendRecord(m_cfg, cur, m_cfg.diff);   // 只记到当前存档位
    if(!GameConfigMgr::saveConfig(m_cfg))
        qWarning() << "本局成绩未能写入磁盘";

    // 结束音效：撞击声(hit)先响，紧接 point.wav 作为“Game Over”提示音
    AudioManager::instance()->playHit();
    m_gameOverSoundTimer->start();

    if(m_scoreCounter) m_scoreCounter->setUiVisible(false);    // 结束界面用面板里的分数
    // 结束页底部四排控件占了地面区域，小鸟留在原地会从按钮缝里露出来，直接藏起来
    if(m_bird) m_bird->setVisible(false);
    clearPickups();
    if(m_scene){
        m_scene->setAutoScroll(true);
        m_scene->hidePauseUi();
        m_scene->showGameOverUi(cur, m_cfg.highScore(), newRec, m_cfg.diff,
                                m_roundCoins, m_maxCombo);
        if(newRec && m_scene->fx()){
            m_scene->fx()->banner("★ 新纪录 ★", QString("本局 %1 分 · 金币 %2").arg(cur).arg(m_roundCoins),
                                  QColor(255, 214, 0));
            AudioManager::instance()->playRecord();
        }
    }

    // 结束瞬间锁 0.9 秒：撞击后玩家往往还在猛按空格，别让他直接跳进下一把
    m_restartLocked = true;
    if(m_scene) m_scene->refreshRestartTip(false);
    m_restartUnlockTimer->start();
}

void GameController::resetGameLogic()
{
    for(PipePair* p : m_pipeList){
        if(m_scene) m_scene->removeItem(p);
        delete p;
    }
    m_pipeList.clear();
    clearPickups();
    resetRoundBonuses();
    if(m_bird){
        m_bird->setVisible(true);
        m_bird->reset(300);
    }
    if(m_scoreCounter) m_scoreCounter->resetRound();
}

void GameController::onKeyPress(int key)
{
    if(key == Qt::Key_Space){
        if(m_state == STATE_TITLE || m_state == STATE_GAMEOVER){
            // 刚撞死的 0.9 秒内不响应：避免手还在空格上，一撞就跳进下一把
            if(m_state == STATE_GAMEOVER && m_restartLocked) return;
            enterPlaying();
        }else if(m_state == STATE_COUNTDOWN){
            // 倒计时期间按空格/点画面都不做任何事，必须等倒计时走完
        }else if(m_state == STATE_PLAYING){
            if(m_bird){
                m_bird->flap(m_slowLeft > 0 ? m_param.lift * 0.88 : m_param.lift);
                if(m_scene && m_scene->fx())
                    m_scene->fx()->burst(m_bird->x() - 10, m_bird->y() + 12,
                                         QColor(255, 255, 255, 200), 3);
            }
            AudioManager::instance()->playWing();
        }
    }else if(key == Qt::Key_P){
        togglePause();
    }else if(key == Qt::Key_M){
        toggleMute();
    }else if(key == Qt::Key_F1){
        if(m_scene) m_scene->showHelpPanel();
        onHelpOpen();
    }else if(key == Qt::Key_Escape){
        if(m_state == STATE_PLAYING) enterPause();        // 游戏中按 Esc 暂停，避免误退出
        else if(m_state == STATE_PAUSE) leavePause();
        else if(m_state == STATE_TITLE || m_state == STATE_GAMEOVER) qApp->quit();
    }
}

void GameController::btnStartGame()
{
    enterPlaying();          // 进入 3 秒倒计时，倒计时结束才开始飞，这期间小鸟保持静止
}

void GameController::btnRestartGame()
{
    enterPlaying();
}

void GameController::togglePause()
{
    if(m_state == STATE_PLAYING) enterPause();
    else if(m_state == STATE_PAUSE) leavePause();
}

void GameController::onHelpOpen()
{
    if(m_state == STATE_PLAYING){
        enterPause();
    }else if(m_state == STATE_COUNTDOWN){
        // 倒计时里翻帮助：把倒计时与“开始！”延迟一并冻住，关掉面板再继续
        m_countTimer->stop();
        m_beginPlayTimer->stop();
        m_countPaused = true;
    }
}

void GameController::refreshAfterPanelClosed()
{
    // 从暂停界面打开帮助/排行榜，关掉面板后应该回到“已暂停”，而不是空白
    if(m_state == STATE_PAUSE && m_scene) m_scene->showPauseUi();
    // 倒计时中途看过帮助：面板关掉后接着数，或在“开始！”阶段接着等 450ms
    if(m_state == STATE_COUNTDOWN && m_countPaused){
        m_countPaused = false;
        if(m_countLeft <= 0) m_beginPlayTimer->start();
        else m_countTimer->start();
    }
}

void GameController::toggleMute()
{
    m_cfg.mute = !m_cfg.mute;
    AudioManager::instance()->setMute(m_cfg.mute);
    GameConfigMgr::saveConfig(m_cfg);
}

void GameController::toggleBgm()
{
    m_cfg.bgmOn = !m_cfg.bgmOn;
    AudioManager::instance()->setBgmOn(m_cfg.bgmOn);
    GameConfigMgr::saveConfig(m_cfg);
}

void GameController::setVolume(int v)
{
    m_cfg.volume = v;
    AudioManager::instance()->setVolume(v);
    GameConfigMgr::saveConfig(m_cfg);
}

void GameController::cycleDifficulty()
{
    int d = static_cast<int>(m_cfg.diff);
    d = (d+1)%3;
    m_cfg.diff = static_cast<Difficulty>(d);
    m_param = GameConfigMgr::getParamByDiff(m_cfg.diff);
    GameConfigMgr::saveConfig(m_cfg);
    // 只刷新“难度：xx”按钮上的字，不重建界面；标题页和结束页两个按钮会一起更新
    if(m_scene) m_scene->refreshDifficultyLabel(m_cfg.diff);
}

void GameController::cycleTheme()
{
    m_cfg.theme = (m_cfg.theme + 1) % Skin::count();
    GameConfigMgr::saveConfig(m_cfg);
    applySkin();
    if(m_scene) m_scene->refreshThemeLabel(m_cfg.theme, m_cfg.night);
}

void GameController::toggleNight()
{
    m_cfg.night = !m_cfg.night;
    GameConfigMgr::saveConfig(m_cfg);
    applySkin();
    if(m_scene) m_scene->refreshThemeLabel(m_cfg.theme, m_cfg.night);
}

void GameController::cycleProfile()
{
    const int n = m_cfg.profiles.size();
    if(n <= 1) return;
    m_cfg.profileIndex = (m_cfg.profileIndex + 1) % n;
    GameConfigMgr::saveConfig(m_cfg);

    if(m_scoreCounter) m_scoreCounter->setHighScore(m_cfg.highScore());
    if(m_scene){
        m_scene->refreshProfileLabel(m_cfg.curP().name);
        m_scene->refreshTotalCoins(m_cfg.curP().coins);
        m_scene->refreshBestLabel(m_cfg.highScore());
        if(m_state == STATE_GAMEOVER) m_scene->refreshGameOverBest(m_cfg.highScore());
    }
}

void GameController::recomputeHighScore()
{
    int best = 0;
    for(const ScoreRecord& r : m_cfg.curP().records){
        if(r.score > best) best = r.score;
    }
    m_cfg.curP().highScore = best;
}

void GameController::clearRecords(int diff)
{
    GameConfigMgr::clearRecords(m_cfg, diff);   // diff<0 时清空该存档位全部记录
    recomputeHighScore();
    GameConfigMgr::saveConfig(m_cfg);
    if(m_scoreCounter) m_scoreCounter->setHighScore(m_cfg.highScore());
    if(m_scene) m_scene->refreshBestLabel(m_cfg.highScore());
}

void GameController::gameTick()
{
    if(m_state != STATE_PLAYING) return;
    if(!m_stepClock.isValid()){
        m_stepClock.start();
        return;
    }

    const qint64 elapsed = m_stepClock.elapsed();
    m_stepClock.restart();
    // 休眠/严重卡顿时最多补 100ms，防止一次追算过多帧
    m_stepAccum += qMin<qint64>(elapsed, 100);

    int steps = 0;
    while(m_stepAccum >= kStepMs && steps < 6 && m_state == STATE_PLAYING){
        m_stepAccum -= kStepMs;
        advanceOneStep();
        ++steps;
    }
    if(steps >= 6) m_stepAccum = 0;   // 丢弃积压，避免追帧导致越卡越慢
}

void GameController::advanceOneStep()
{
    const qreal dtMs = kStepMs;
    const int score = m_scoreCounter ? m_scoreCounter->getRoundScore() : 0;

    // 渐进难度：每得 1 分速度 +2.5%，最多 +45%；后期明显更紧张
    const qreal boost = qMin<qreal>(0.45, score * 0.025);
    const qreal slowFactor = m_slowLeft > 0 ? 0.62 : 1.0;
    const qreal speed = m_param.pipeSpeed * (1.0 + boost) * slowFactor;
    const qreal gravity = m_param.gravity * (m_slowLeft > 0 ? 0.74 : 1.0);

    if(m_slowLeft > 0) m_slowLeft = qMax<qreal>(0, m_slowLeft - dtMs);
    if(m_invincibleLeft > 0){
        m_invincibleLeft = qMax<qreal>(0, m_invincibleLeft - dtMs);
        if(m_bird)
            m_bird->setOpacity(m_invincibleLeft > 0 && qSin(m_invincibleLeft / 55.0) > 0 ? 0.42 : 1.0);
    }
    if(m_scene && m_scene->fx()) m_scene->fx()->setSlowTint(m_slowLeft > 0);

    //小鸟物理
    if(m_bird) m_bird->updatePhysic(gravity);

    //管道生成：列表为空或最后一组已经移动到 x<200 时再生成
    if(m_pipeList.isEmpty() || m_pipeList.last()->x() < 200){
        spawnPipe();
    }

    //移动管道与可收集物
    for(PipePair* p : m_pipeList) p->move(speed);
    updatePickups(speed, dtMs);

    //回收移出屏幕的管道
    for(int i=m_pipeList.size()-1;i>=0;--i){
        PipePair* pp = m_pipeList[i];
        if(pp->x() < -70){
            m_pipeList.removeAt(i);
            if(m_scene) m_scene->removeItem(pp);
            delete pp;
        }
    }

    if(m_scene) m_scene->scrollBackground(speed);

    checkScore();
    checkPickups();
    updateHud();

    if(checkCollision()){
        enterGameOver();
        return;
    }

    //小鸟掉到地面也算失败；有护盾时免死并弹起
    if(m_bird && m_bird->y() >= 560){
        if(m_shield > 0){
            m_shield = 0;
            m_invincibleLeft = 1100;
            m_bird->setShieldGlow(false);
            m_bird->setVy(m_param.lift * 1.5);
            AudioManager::instance()->playShield();
            if(m_scene && m_scene->fx()){
                m_scene->fx()->burst(m_bird->x(), 552, QColor(100, 210, 255), 20, true);
                m_scene->fx()->floatText(m_bird->x(), 512, "护盾抵挡！", QColor(110, 220, 255), 15);
                m_scene->fx()->flash(0.25);
                m_scene->shakeRequested();
            }
        }else{
            enterGameOver();
        }
    }
}

void GameController::spawnPipe()
{
    const int score = m_scoreCounter ? m_scoreCounter->getRoundScore() : 0;
    const int gap = qMax(130, m_param.pipeGap - static_cast<int>(score * 1.4));
    PipePair* pp = new PipePair(gap, m_param.pipeSpeed);
    if(m_scene) m_scene->addItem(pp);
    m_pipeList.append(pp);
    spawnPickups(pp);
}

void GameController::spawnPickups(const PipePair *pp)
{
    if(!pp || !m_scene) return;
    QRandomGenerator* rng = QRandomGenerator::global();
    const qreal top = pp->gapTop() + 34;
    const qreal bottom = pp->gapBottom() - 34;
    if(bottom <= top) return;
    const qreal mid = (top + bottom) * 0.5;

    const int n = rng->bounded(1, 4);        // 每组管道 1~3 枚金币
    for(int i = 0; i < n; ++i){
        const qreal x = 400 + PipePair::kPipeWidth * 0.5 + 26 + i * 28;
        const qreal y = qBound(top, mid + qSin(i * 1.15) * (bottom - top) * 0.22, bottom);
        Pickup* coin = new Pickup(Pickup::COIN, x, y);
        m_scene->addItem(coin);
        m_pickups.append(coin);
    }

    // 约 28% 概率出现道具：蓝护盾 / 紫慢动作时钟
    if(rng->bounded(100) < 28){
        const Pickup::Type t = (rng->bounded(100) < 55) ? Pickup::SHIELD : Pickup::SLOW;
        const qreal x = 400 + PipePair::kPipeWidth * 0.5 + 26 + n * 28 + 10;
        const qreal y = qBound(top, mid + (t == Pickup::SHIELD ? -18 : 18), bottom);
        Pickup* item = new Pickup(t, x, y);
        m_scene->addItem(item);
        m_pickups.append(item);
    }
}

void GameController::updatePickups(qreal speed, qreal dtMs)
{
    for(int i = m_pickups.size() - 1; i >= 0; --i){
        Pickup* p = m_pickups[i];
        p->advanceStep(speed, dtMs);
        if(p->x() < -60){
            m_pickups.removeAt(i);
            if(m_scene) m_scene->removeItem(p);
            delete p;
        }
    }
}

void GameController::checkPickups()
{
    if(!m_bird || !m_scene) return;
    const QPointF birdCenter = m_bird->sceneBoundingRect().center();
    for(int i = m_pickups.size() - 1; i >= 0; --i){
        Pickup* p = m_pickups[i];
        if(!p->hits(birdCenter, m_bird->collectRadius())) continue;

        const QPointF pos = p->scenePos();
        const Pickup::Type t = p->pickupType();
        m_pickups.removeAt(i);
        m_scene->removeItem(p);
        delete p;

        FxItem* fx = m_scene->fx();
        if(t == Pickup::COIN){
            m_roundCoins++;
            AudioManager::instance()->playCoin();
            if(fx){
                fx->burst(pos.x(), pos.y(), QColor(255, 215, 60), 10, true);
                fx->floatText(pos.x() - 8, pos.y() - 8, "+1 金币", QColor(255, 220, 90), 13);
            }
        }else{
            grantPower(t);
        }
    }
}

void GameController::grantPower(Pickup::Type type)
{
    FxItem* fx = m_scene ? m_scene->fx() : nullptr;
    const QPointF pos = m_bird ? m_bird->sceneBoundingRect().center() : QPointF(100, 300);
    AudioManager::instance()->playPower();

    if(type == Pickup::SHIELD){
        m_shield = 1;
        if(m_bird) m_bird->setShieldGlow(true);
        if(fx){
            fx->burst(pos.x(), pos.y(), QColor(90, 205, 255), 18, true);
            fx->banner("护盾就位", "可抵挡一次撞击", QColor(110, 220, 255));
        }
    }else{
        m_slowLeft = 4000;
        if(fx){
            fx->burst(pos.x(), pos.y(), QColor(190, 130, 255), 18, true);
            fx->banner("时间减速", "4 秒内放慢节奏", QColor(205, 155, 255));
        }
    }
}

void GameController::clearPickups()
{
    for(Pickup* p : m_pickups){
        if(m_scene) m_scene->removeItem(p);
        delete p;
    }
    m_pickups.clear();
}

void GameController::resetRoundBonuses()
{
    m_roundCoins = 0;
    m_combo = 0;
    m_maxCombo = 0;
    m_shield = 0;
    m_slowLeft = 0;
    m_invincibleLeft = 0;
    m_recordAnnounced = false;
    if(m_bird){
        m_bird->setShieldGlow(false);
        m_bird->setOpacity(1.0);
    }
    if(m_scene && m_scene->fx()){
        m_scene->fx()->setSlowTint(false);
        m_scene->fx()->clear();
    }
}

void GameController::updateHud()
{
    if(!m_scene) return;
    QString buff;
    if(m_shield > 0) buff += "护盾：生效中   ";
    if(m_slowLeft > 0) buff += QString("慢动作：%1 秒").arg(QString::number(m_slowLeft / 1000.0, 'f', 1));
    const int best = qMax(m_cfg.highScore(), m_scoreCounter ? m_scoreCounter->getRoundScore() : 0);
    m_scene->refreshHud(m_roundCoins, m_combo, best, buff.trimmed());
}

bool GameController::checkCollision()
{
    if(!m_bird || m_invincibleLeft > 0) return false;
    for(PipePair* p : m_pipeList){
        if(!p->collidesWithBird(m_bird)) continue;
        if(m_shield > 0){
            // 护盾抵消一次撞管，并给 1.1 秒无敌与闪烁，避免连续帧反复消耗
            m_shield = 0;
            m_invincibleLeft = 1100;
            m_bird->setShieldGlow(false);
            const QPointF pos = m_bird->sceneBoundingRect().center();
            AudioManager::instance()->playShield();
            if(m_scene && m_scene->fx()){
                m_scene->fx()->burst(pos.x(), pos.y(), QColor(100, 210, 255), 22, true);
                m_scene->fx()->floatText(pos.x(), pos.y() - 22, "护盾抵挡！", QColor(110, 220, 255), 15);
                m_scene->fx()->flash(0.3);
                m_scene->shakeRequested();
            }
            return false;
        }
        return true;
    }
    return false;
}

void GameController::checkScore()
{
    if(!m_bird || !m_scoreCounter) return;
    FxItem* fx = m_scene ? m_scene->fx() : nullptr;
    for(PipePair* p : m_pipeList){
        // 必须按实际管宽判断，写死 50 会比 62 宽的新管道提前 12px 计分
        if(!p->isScored() && (p->x() + PipePair::kPipeWidth < m_bird->x())){
            p->markScored();
            m_scoreCounter->addRoundScore();
            m_combo++;
            m_maxCombo = qMax(m_maxCombo, m_combo);

            const int sc = m_scoreCounter->getRoundScore();
            const QPointF pos = m_bird->sceneBoundingRect().center();
            if(fx){
                fx->burst(p->x() + PipePair::kPipeWidth, pos.y(), QColor(255, 230, 120), 10, true);
                fx->floatText(pos.x() - 6, pos.y() - 36, "+1", QColor(255, 235, 130), 19);
            }
            // 连击成就：5 / 10 / 20 / 30 连过触发横幅
            if(m_combo == 5 || m_combo == 10 || m_combo == 20 || m_combo == 30){
                static const QColor kAchievement = QColor(255, 205, 80);
                if(fx) fx->banner(QString("%1 连击！").arg(m_combo), "稳如老鸟，继续保持", kAchievement);
                AudioManager::instance()->playRecord();
            }
            // 超过历史最高分时立刻庆祝，不等到结束页
            if(!m_recordAnnounced && m_cfg.highScore() > 0 && sc > m_cfg.highScore()){
                m_recordAnnounced = true;
                if(fx) fx->banner("★ 新纪录 ★", "已超越历史最佳，继续冲！", QColor(255, 214, 0));
                AudioManager::instance()->playRecord();
            }
        }
    }
}
