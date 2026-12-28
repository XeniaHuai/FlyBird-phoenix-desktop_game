#ifndef GAMECONFIG_H
#define GAMECONFIG_H

#include <QString>
#include <QDateTime>
#include <QList>

enum Difficulty{
    DIFF_EASY,
    DIFF_NORMAL,
    DIFF_HARD
};

struct GameParam{
    qreal gravity;
    qreal lift;
    int pipeGap;
    int pipeSpeed;
};

struct ScoreRecord{
    int score;
    QString date;
    Difficulty diff;
};

// 一个存档位：换人玩不串成绩
struct Profile
{
    QString name = QStringLiteral("玩家");
    int highScore = 0;
    int coins = 0;                 // 累计收集金币
    QList<ScoreRecord> records;
};

struct GameConfig
{
    QString uuid;
    Difficulty diff = DIFF_NORMAL;
    int volume = 50;
    bool mute = false;
    bool bgmOn = true;             // 背景音乐开关（独立于音效静音）
    int theme = 1;                 // 皮肤：0青 1绿 2橙 3粉 4紫 5红 6黄
    bool night = false;            // 昼夜背景
    int profileIndex = 0;          // 当前存档位
    QList<Profile> profiles;       // 固定 3 个档位

    Profile& curP(){
        if(profileIndex < 0 || profileIndex >= profiles.size()) profileIndex = 0;
        return profiles[profileIndex];
    }
    const Profile& curP() const {
        int i = (profileIndex < 0 || profileIndex >= profiles.size()) ? 0 : profileIndex;
        return profiles[i];
    }
    int highScore() const { return curP().highScore; }
};

// 皮肤资源表：7 套颜色（青/绿/橙/粉/紫/红/黄）
namespace Skin
{
int count();
int clamp(int idx);
QString name(int idx);
QString skyPath(int idx);
QString birdPath(int idx);
QString pipePath(int idx);
}

namespace GameConfigMgr
{
// 难度参数表
GameParam getParamByDiff(Difficulty d);

// config.json（含三个存档位）
GameConfig loadConfig();
bool saveConfig(const GameConfig& cfg);

// 成绩：只操作当前档位
QList<ScoreRecord> recordsOfDiff(const GameConfig& cfg, Difficulty d);
void appendRecord(GameConfig& cfg, int score, Difficulty d);
void clearRecords(GameConfig& cfg, int diff);   // diff<0 表示清空当前档位全部难度

// 数据根目录：优先程序所在目录的 data，只读安装目录时回退到系统应用数据目录
QString dataRoot();

// 确保 data、data/share 文件夹存在
bool ensureDataDir();
}

#endif // GAMECONFIG_H