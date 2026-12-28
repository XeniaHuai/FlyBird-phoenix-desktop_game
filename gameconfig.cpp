#include "gameconfig.h"
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QUuid>

// ---------------------------------------------------------------- 难度参数
// 帧定时器是 16ms（约 60FPS），所以这里的数值都是“每帧增量”。
// 原来 gravity=0.7 换算成加速度约 2500px/s²，从屏幕中间掉到地面只要 0.45 秒，
// 手感上就是“还没反应过来就死了”，所以三档整体放慢。
GameParam GameConfigMgr::getParamByDiff(Difficulty d)
{
    GameParam p;
    if(d == DIFF_EASY){
        p.gravity = 0.30;      // ≈1080px/s²
        p.lift = -6.2;         // 一次点击上冲约 64px（原来 36px，跳不上去）
        p.pipeGap = 230;
        p.pipeSpeed = 1.8;     // ≈108px/s
    }else if(d == DIFF_HARD){
        p.gravity = 0.42;      // ≈1520px/s²
        p.lift = -6.6;         // 约 52px
        p.pipeGap = 172;
        p.pipeSpeed = 2.6;     // ≈156px/s
    }else{
        p.gravity = 0.36;      // ≈1300px/s²
        p.lift = -6.4;         // 约 57px
        p.pipeGap = 198;
        p.pipeSpeed = 2.2;     // ≈132px/s
    }
    return p;
}

// ---------------------------------------------------------------- 皮肤表
namespace
{
struct SkinEntry{
    const char* name;
    const char* sky;
    const char* bird;
    const char* pipe;
};

// 素材包里没有 PinkBird，粉色主题借用红鸟；也没有 CyanSky，青色主题用 BlueSky
const SkinEntry kSkins[] = {
    { "青", ":/assets/images/skins/cyan-sky.png",   ":/assets/images/skins/cyan-bird.png",   ":/assets/images/skins/cyan-pipe.png"   },
    { "绿", ":/assets/images/skins/green-sky.png",  ":/assets/images/skins/green-bird.png",  ":/assets/images/skins/green-pipe.png"  },
    { "橙", ":/assets/images/skins/orange-sky.png", ":/assets/images/skins/orange-bird.png", ":/assets/images/skins/orange-pipe.png" },
    { "粉", ":/assets/images/skins/pink-sky.png",   ":/assets/images/skins/red-bird.png",    ":/assets/images/skins/pink-pipe.png"   },
    { "紫", ":/assets/images/skins/purple-sky.png", ":/assets/images/skins/purple-bird.png", ":/assets/images/skins/purple-pipe.png" },
    { "红", ":/assets/images/skins/red-sky.png",    ":/assets/images/skins/red-bird.png",    ":/assets/images/skins/red-pipe.png"    },
    { "黄", ":/assets/images/skins/yellow-sky.png", ":/assets/images/skins/yellow-bird.png", ":/assets/images/skins/yellow-pipe.png" },
};
}

int Skin::count(){ return static_cast<int>(sizeof(kSkins)/sizeof(kSkins[0])); }

int Skin::clamp(int idx)
{
    if(idx < 0 || idx >= count()) return 1;   // 越界就回到“绿”
    return idx;
}

QString Skin::name(int idx){ return QString::fromUtf8(kSkins[clamp(idx)].name); }
QString Skin::skyPath(int idx){ return QString::fromUtf8(kSkins[clamp(idx)].sky); }
QString Skin::birdPath(int idx){ return QString::fromUtf8(kSkins[clamp(idx)].bird); }
QString Skin::pipePath(int idx){ return QString::fromUtf8(kSkins[clamp(idx)].pipe); }

// ---------------------------------------------------------------- 存档
QString GameConfigMgr::dataRoot()
{
    // 优先放在程序所在目录（符合"运行目录 data 文件夹"的约定），
    // 若程序装在 Program Files 等只读位置，则回退到系统应用数据目录。
    const QString appDir = QCoreApplication::applicationDirPath();
    if(!appDir.isEmpty() && QFileInfo(appDir).isWritable())
        return appDir + QStringLiteral("/data");

    QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if(base.isEmpty()) base = QDir::homePath();
    return base + QStringLiteral("/data");
}

bool GameConfigMgr::ensureDataDir()
{
    const QString root = dataRoot();
    QDir dir;
    if(!dir.exists(root) && !dir.mkpath(root)){
        qWarning() << "无法创建数据目录：" << root;
        return false;
    }
    const QString share = root + QStringLiteral("/share");
    if(!dir.exists(share) && !dir.mkpath(share)){
        qWarning() << "无法创建分享目录：" << share;
        return false;
    }
    return true;
}

namespace
{
// 从旧版"当前工作目录/data"一次性迁移存档，避免升级后成绩丢失
void migrateLegacyData(const QString& destRoot)
{
    const QString legacyDir = QDir::currentPath() + QStringLiteral("/data");
    if(legacyDir == destRoot) return;
    const QString legacyCfg = legacyDir + QStringLiteral("/config.json");
    const QString destCfg = destRoot + QStringLiteral("/config.json");
    if(!QFileInfo::exists(legacyCfg) || QFileInfo::exists(destCfg)) return;

    QDir legacy(legacyDir);
    for(const QString& name : legacy.entryList(QDir::Files)){
        const QString from = legacyDir + QLatin1Char('/') + name;
        const QString to = destRoot + QLatin1Char('/') + name;
        if(!QFileInfo::exists(to)) QFile::copy(from, to);
    }
    const QString legacyShare = legacyDir + QStringLiteral("/share");
    const QString destShare = destRoot + QStringLiteral("/share");
    if(QDir(legacyShare).exists() && QDir(destShare).exists()){
        for(const QString& name : QDir(legacyShare).entryList(QDir::Files)){
            const QString to = destShare + QLatin1Char('/') + name;
            if(!QFileInfo::exists(to))
                QFile::copy(legacyShare + QLatin1Char('/') + name, to);
        }
    }
    qInfo() << "已将旧版存档迁移到" << destRoot;
}
}

namespace
{
QJsonObject recordToJson(const ScoreRecord& r)
{
    QJsonObject o;
    o["score"] = r.score;
    o["date"] = r.date;
    o["diff"] = static_cast<int>(r.diff);
    return o;
}

ScoreRecord recordFromJson(const QJsonObject& o)
{
    ScoreRecord r;
    r.score = o["score"].toInt();
    r.date = o["date"].toString();
    int d = o["diff"].toInt(static_cast<int>(DIFF_NORMAL));
    if(d < 0 || d > 2) d = static_cast<int>(DIFF_NORMAL);
    r.diff = static_cast<Difficulty>(d);
    return r;
}

// 老版本把成绩单独写在 records.json，这里做一次性迁移
QList<ScoreRecord> legacyRecords()
{
    QList<ScoreRecord> res;
    QFile f(GameConfigMgr::dataRoot() + QStringLiteral("/records.json"));
    if(!f.open(QIODevice::ReadOnly)) return res;
    auto arr = QJsonDocument::fromJson(f.readAll()).array();
    for(const auto& item : arr) res.append(recordFromJson(item.toObject()));
    f.close();
    return res;
}

void initDefaultProfiles(GameConfig& cfg)
{
    for(int i=0;i<3;i++){
        Profile p;
        p.name = QStringLiteral("玩家%1").arg(i+1);
        cfg.profiles.append(p);
    }
    cfg.curP().records = legacyRecords();
    for(const auto& r : cfg.curP().records)
        if(r.score > cfg.curP().highScore) cfg.curP().highScore = r.score;
}
}

GameConfig GameConfigMgr::loadConfig()
{
    ensureDataDir();
    const QString root = dataRoot();
    migrateLegacyData(root);

    GameConfig cfg;
    cfg.uuid = QUuid::createUuid().toString();

    const QString cfgPath = root + QStringLiteral("/config.json");
    QFile f(cfgPath);
    if(!f.open(QIODevice::ReadOnly)){
        initDefaultProfiles(cfg);
        saveConfig(cfg);
        return cfg;
    }

    const QByteArray raw = f.readAll();
    f.close();

    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &parseErr);
    if(parseErr.error != QJsonParseError::NoError || !doc.isObject()){
        // 文件截断/损坏时保留一份现场，避免直接覆盖丢失用户数据
        qWarning() << "配置文件损坏，已恢复默认配置：" << parseErr.errorString();
        QFile::rename(cfgPath, cfgPath + QStringLiteral(".broken"));
        initDefaultProfiles(cfg);
        saveConfig(cfg);
        return cfg;
    }
    const QJsonObject obj = doc.object();

    cfg.uuid = obj["uuid"].toString(cfg.uuid);
    int d = obj["diff"].toInt(static_cast<int>(DIFF_NORMAL));
    if(d < 0 || d > 2) d = static_cast<int>(DIFF_NORMAL);   // 防止配置文件写坏导致越界
    cfg.diff = static_cast<Difficulty>(d);
    cfg.volume = obj["volume"].toInt(50);
    if(cfg.volume < 0) cfg.volume = 0;
    if(cfg.volume > 100) cfg.volume = 100;
    cfg.mute = obj["mute"].toBool(false);
    cfg.bgmOn = obj["bgmOn"].toBool(true);
    cfg.theme = Skin::clamp(obj["theme"].toInt(1));
    cfg.night = obj["night"].toBool(false);

    const QJsonArray arr = obj["profiles"].toArray();
    for(const auto& item : arr){
        const QJsonObject po = item.toObject();
        Profile p;
        p.name = po["name"].toString(QStringLiteral("玩家"));
        p.highScore = po["highScore"].toInt(0);
        p.coins = po["coins"].toInt(0);
        for(const auto& ro : po["records"].toArray())
            p.records.append(recordFromJson(ro.toObject()));
        cfg.profiles.append(p);
    }
    // 兼容：没有 profiles 字段的旧配置
    if(cfg.profiles.isEmpty()){
        Profile p;
        p.name = QStringLiteral("玩家1");
        p.highScore = obj["highScore"].toInt(0);
        p.records = legacyRecords();
        cfg.profiles.append(p);
    }
    while(cfg.profiles.size() < 3){
        Profile p;
        p.name = QStringLiteral("玩家%1").arg(cfg.profiles.size()+1);
        cfg.profiles.append(p);
    }
    // 防止配置文件被手改/写坏：best 至少不低于历史记录，且不允许为负数
    for(auto& p : cfg.profiles){
        for(const auto& r : p.records)
            if(r.score > p.highScore) p.highScore = r.score;
        if(p.highScore < 0) p.highScore = 0;
    }
    cfg.profileIndex = obj["profileIndex"].toInt(0);
    if(cfg.profileIndex < 0 || cfg.profileIndex >= cfg.profiles.size()) cfg.profileIndex = 0;
    return cfg;
}

bool GameConfigMgr::saveConfig(const GameConfig &cfg)
{
    if(!ensureDataDir()) return false;

    QJsonObject obj;
    obj["uuid"] = cfg.uuid;
    obj["diff"] = static_cast<int>(cfg.diff);
    obj["volume"] = cfg.volume;
    obj["mute"] = cfg.mute;
    obj["bgmOn"] = cfg.bgmOn;
    obj["theme"] = cfg.theme;
    obj["night"] = cfg.night;
    obj["profileIndex"] = cfg.profileIndex;
    // 兼容字段：老版本读 highScore
    obj["highScore"] = cfg.highScore();

    QJsonArray profiles;
    for(const auto& p : cfg.profiles){
        QJsonObject po;
        po["name"] = p.name;
        po["highScore"] = p.highScore;
        po["coins"] = p.coins;
        QJsonArray recs;
        for(const auto& r : p.records) recs.append(recordToJson(r));
        po["records"] = recs;
        profiles.append(po);
    }
    obj["profiles"] = profiles;

    // 先写临时文件再原子替换，避免写入中途崩溃导致 config.json 截断损坏
    const QString path = dataRoot() + QStringLiteral("/config.json");
    const QString tmp = path + QStringLiteral(".tmp");
    QFile f(tmp);
    if(!f.open(QIODevice::WriteOnly | QIODevice::Truncate)){
        qWarning() << "无法写入配置文件：" << tmp;
        return false;
    }
    const QByteArray bytes = QJsonDocument(obj).toJson();
    if(f.write(bytes) != bytes.size()){
        qWarning() << "配置文件写入不完整：" << tmp;
        f.close();
        f.remove();
        return false;
    }
    f.flush();
    f.close();

    QFile::remove(path);
    if(!QFile::rename(tmp, path)){
        qWarning() << "无法替换配置文件：" << path;
        f.remove();
        return false;
    }
    return true;
}

QList<ScoreRecord> GameConfigMgr::recordsOfDiff(const GameConfig &cfg, Difficulty d)
{
    QList<ScoreRecord> res;
    for(const auto& r : cfg.curP().records)
        if(r.diff == d) res.append(r);
    return res;
}

void GameConfigMgr::appendRecord(GameConfig &cfg, int score, Difficulty d)
{
    ScoreRecord rec;
    rec.score = score;
    rec.date = QDateTime::currentDateTime().toString("yyyy-MM-dd");
    rec.diff = d;
    cfg.curP().records.append(rec);
    while(cfg.curP().records.size() > 100) cfg.curP().records.removeFirst();   // 每档最多留 100 条
}

void GameConfigMgr::clearRecords(GameConfig &cfg, int diff)
{
    if(diff < 0){
        cfg.curP().records.clear();
    }else{
        for(int i=cfg.curP().records.size()-1;i>=0;--i)
            if(static_cast<int>(cfg.curP().records[i].diff) == diff)
                cfg.curP().records.removeAt(i);
    }
}