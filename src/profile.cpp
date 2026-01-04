#include "profile.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QStandardPaths>

// Convert LevelBest to JSON
static QJsonObject levelBestToJson(const LevelBest &b) {
    QJsonObject o;
    o["completed"] = b.completed;
    o["bestMoves"] = b.bestMoves;
    o["bestGates"] = b.bestGates;
    o["timesCompleted"] = b.timesCompleted;
    if (b.lastCompletedUtc.isValid()) {
        o["lastCompletedUtc"] = b.lastCompletedUtc.toString(Qt::ISODateWithMs);
    }
    return o;
}

// Read LevelBest from JSON
static LevelBest levelBestFromJson(const QJsonObject &o) {
    LevelBest b;
    b.completed = o.value("completed").toBool(false);
    b.bestMoves = o.value("bestMoves").toInt(-1);
    b.bestGates = o.value("bestGates").toInt(-1);
    b.timesCompleted = o.value("timesCompleted").toInt(0);

    QString ts = o.value("lastCompletedUtc").toString();
    if (!ts.isEmpty()) {
        QDateTime dt = QDateTime::fromString(ts, Qt::ISODateWithMs);
        if (dt.isValid()) {
            b.lastCompletedUtc = dt;
        }
    }
    return b;
}

// Get default profile path
QString ProfileStore::defaultProfilePath() {
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(base);
    return QDir(base).filePath("profile.json");
}

// Load profile from file
bool ProfileStore::load(PlayerProfile &outProfile, QString *outError) {
    QString path = defaultProfilePath();
    QFile f(path);
    
    if (!f.exists()) {
        outProfile = PlayerProfile{};
        return true;
    }

    if (!f.open(QIODevice::ReadOnly)) {
        if (outError) *outError = f.errorString();
        return false;
    }

    QByteArray data = f.readAll();
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (outError) *outError = err.errorString();
        return false;
    }

    QJsonObject root = doc.object();

    // Load level completion data
    outProfile.bestByLevelId.clear();
    QJsonObject best = root.value("bestByLevelId").toObject();
    for (auto it = best.begin(); it != best.end(); ++it) {
        if (it.value().isObject()) {
            outProfile.bestByLevelId.insert(it.key(), levelBestFromJson(it.value().toObject()));
        }
    }

    return true;
}

// Save profile to file
bool ProfileStore::save(const PlayerProfile &profile, QString *outError) {
    QString path = defaultProfilePath();

    QJsonObject root;

    // Save level progress
    QJsonObject best;
    for (auto it = profile.bestByLevelId.begin(); it != profile.bestByLevelId.end(); ++it) {
        best[it.key()] = levelBestToJson(it.value());
    }
    root["bestByLevelId"] = best;

    QJsonDocument doc(root);

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (outError) *outError = f.errorString();
        return false;
    }
    f.write(doc.toJson(QJsonDocument::Indented));
    return true;
}

// Record a level completion
void ProfileStore::recordLevelResult(PlayerProfile &profile, const QString &levelId, int moves, int gates) {
    if (levelId.isEmpty()) return;

    LevelBest b = profile.bestByLevelId.value(levelId, LevelBest{});
    b.completed = true;
    b.timesCompleted += 1;
    b.lastCompletedUtc = QDateTime::currentDateTimeUtc();

    // Update best moves
    if (moves >= 0) {
        if (b.bestMoves < 0 || moves < b.bestMoves) {
            b.bestMoves = moves;
        }
    }

    // Update best gates
    if (gates >= 0) {
        if (b.bestGates < 0 || gates < b.bestGates) {
            b.bestGates = gates;
        }
    }

    profile.bestByLevelId.insert(levelId, b);
}
