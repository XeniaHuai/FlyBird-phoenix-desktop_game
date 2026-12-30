#ifndef AUDIOMANAGER_H
#define AUDIOMANAGER_H

#include <QObject>
#include <QUrl>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QHash>
#include <QSoundEffect>

class QAudioSink;
class QIODevice;

// 音效管理：全部懒加载。
// 构造函数里不创建任何 QMediaPlayer / QAudioOutput，
// 只有真正第一次播放某个音效时才创建对应播放器，避免启动阶段初始化多媒体后端导致崩溃。
class AudioManager : public QObject
{
    Q_OBJECT
public:
    static AudioManager* instance();

    void playWing();
    void playPoint();
    void playHit();
    void playCoin();
    void playPower();
    void playShield();
    void playRecord();
    void warmUp();                    // 空闲时静音预热各音效解码器，消除第一局首次拍翅卡顿
    void setVolume(int v);
    int getVolume() const;
    void setMute(bool b);
    bool isMuted() const;

    // 背景音乐：内嵌在 qrc 中，启动不合成、不写临时文件
    void startBgm();                  // 开始（或继续）循环播放
    void pauseBgm(bool paused);
    bool isBgmRunning() const;

    void setBgmOn(bool on);           // 背景音乐总开关（和音效静音是两件事）
    bool isBgmOn() const { return m_bgmOn; }

private:
    explicit AudioManager(QObject *parent = nullptr);

    // 短音效使用 QSoundEffect：解码与混音在多媒体线程/缓冲中完成，
    // 反复播放不会同步 stop/play 阻塞 GUI 线程。首次调用时创建并缓存。
    QSoundEffect* ensureEffect(const QString& key, const QString& file);
    void playSfx(const QString& key, const QString& file);

    static AudioManager* m_instance;

    QHash<QString, QSoundEffect*> m_effects;   // 短音效通道，按 key 缓存

    // BGM 与音效共用 QMediaPlayer + QAudioOutput，音源为 qrc 内嵌的 bgm.wav
    QMediaPlayer* m_bgmPlayer = nullptr;
    QAudioOutput* m_bgmAudioOut = nullptr;
    qreal bgmGain() const;         // BGM 比音效轻，避免盖住碰撞声

    int m_vol;
    bool m_mute;
    bool m_bgmOn = true;           // 背景音乐开关（独立于音效静音）
};

#endif // AUDIOMANAGER_H
