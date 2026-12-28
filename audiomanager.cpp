#include "audiomanager.h"

#include <QApplication>

// 所有音效与背景音乐均已统一为 16bit PCM WAV 并内嵌 qrc：
// 不再需要首次播放时才加载 Ogg/Vorbis 解码插件，第一局第一次拍翅不会卡顿。
// 启动阶段也不再合成波形或写临时文件。
AudioManager* AudioManager::m_instance = nullptr;

AudioManager::AudioManager(QObject *parent)
    : QObject(parent), m_vol(50), m_mute(false)
{
    // 这里故意什么都不创建：避免启动阶段初始化多媒体后端导致崩溃
}

AudioManager *AudioManager::instance()
{
    if(m_instance == nullptr){
        // 挂到 qApp 上，随应用退出统一释放
        m_instance = new AudioManager(qApp);
    }
    return m_instance;
}

QSoundEffect* AudioManager::ensureEffect(const QString& key, const QString& file)
{
    auto it = m_effects.find(key);
    if(it != m_effects.end() && it.value()) return it.value();

    QSoundEffect* effect = new QSoundEffect(this);
    effect->setSource(QUrl(QString("qrc:/assets/sound/%1").arg(file)));
    effect->setLoopCount(1);
    effect->setVolume(m_vol / 100.0);
    m_effects.insert(key, effect);
    return effect;
}

void AudioManager::playWing()   { playSfx("wing",   "wing.wav"); }
void AudioManager::playPoint()  { playSfx("point",  "point.wav"); }
void AudioManager::playHit()    { playSfx("hit",    "hit.wav"); }
void AudioManager::playCoin()   { playSfx("coin",   "coin.wav"); }
void AudioManager::playPower()  { playSfx("power",  "power.wav"); }
void AudioManager::playShield() { playSfx("shield", "shield.wav"); }
void AudioManager::playRecord() { playSfx("record", "record.wav"); }

void AudioManager::playSfx(const QString& key, const QString& file)
{
    if(m_mute) return;
    QSoundEffect* effect = ensureEffect(key, file);
    if(!effect) return;
    // QSoundEffect 的 play() 异步启动并在已播放时从头重播；不要调用会
    // 同步销毁音频设备的 QMediaPlayer::stop()，否则每次拍翅都会卡住 GUI 线程。
    effect->setVolume(m_vol / 100.0);
    effect->play();
}

void AudioManager::warmUp()
{
    // 标题页空闲时静音预热全部短音效，使第一局第一次拍翅/得分/碰撞
    // 也不再临时创建播放器或首次解码。
    static const struct { const char* key; const char* file; } kSfx[] = {
        {"wing", "wing.wav"}, {"point", "point.wav"}, {"hit", "hit.wav"},
        {"coin", "coin.wav"}, {"power", "power.wav"}, {"shield", "shield.wav"},
        {"record", "record.wav"}
    };
    for(const auto& s : kSfx){
        QSoundEffect* effect = ensureEffect(QString::fromLatin1(s.key), QString::fromLatin1(s.file));
        if(!effect) continue;
        effect->setVolume(0.0);       // 静音预热，听不到声音
        effect->play();
    }
}

void AudioManager::setVolume(int v)
{
    if(v < 0) v = 0;
    if(v > 100) v = 100;
    m_vol = v;

    const qreal vol = m_vol / 100.0;
    for(QSoundEffect* effect : m_effects){
        if(effect) effect->setVolume(vol);
    }
    if(m_bgmAudioOut)   m_bgmAudioOut->setVolume(bgmGain());
}

// ------------------------------------------------------------------ BGM
qreal AudioManager::bgmGain() const
{
    if(m_mute || !m_bgmOn) return 0.0;
    return (m_vol / 100.0) * 0.75;      // 比音效轻一点，但保证听得清
}

bool AudioManager::isBgmRunning() const
{
    return m_bgmPlayer != nullptr && m_bgmPlayer->playbackState() == QMediaPlayer::PlayingState;
}

void AudioManager::startBgm()
{
    if(m_bgmPlayer) {                   // 已经建好播放器：只需要保证在放
        if(!m_mute && m_bgmOn && m_bgmPlayer->playbackState() != QMediaPlayer::PlayingState)
            m_bgmPlayer->play();
        return;
    }

    m_bgmPlayer = new QMediaPlayer(this);
    m_bgmAudioOut = new QAudioOutput(this);
    m_bgmPlayer->setAudioOutput(m_bgmAudioOut);
    m_bgmAudioOut->setVolume(bgmGain());
    m_bgmPlayer->setSource(QUrl("qrc:/assets/sound/bgm.wav"));
    m_bgmPlayer->setLoops(QMediaPlayer::Infinite);
    if(!m_mute && m_bgmOn)
        m_bgmPlayer->play();
}

// 背景音乐开关：只调音量不改播放状态，来回切不会“跳一下”
void AudioManager::setBgmOn(bool on)
{
    m_bgmOn = on;
    if(m_bgmAudioOut) m_bgmAudioOut->setVolume(bgmGain());
    if(m_bgmPlayer && on && !m_mute && m_bgmPlayer->playbackState() != QMediaPlayer::PlayingState)
        m_bgmPlayer->play();
}

void AudioManager::pauseBgm(bool paused)
{
    if(!m_bgmPlayer) return;
    if(paused) m_bgmPlayer->pause();
    else{
        if(!m_mute && m_bgmOn) m_bgmPlayer->play();
    }
}

int AudioManager::getVolume() const
{
    return m_vol;
}

void AudioManager::setMute(bool b)
{
    m_mute = b;
    if(m_bgmAudioOut) m_bgmAudioOut->setVolume(bgmGain());
}

bool AudioManager::isMuted() const
{
    return m_mute;
}
