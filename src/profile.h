#ifndef PROFILE_H
#define PROFILE_H

#include <QString>
#include <QHash>
#include <QDateTime>

// Tracks completion data for each level
struct LevelBest {
    bool completed = false;
    int bestMoves = -1;       // lower is better; -1 = not set
    int bestGates = -1;       // lower is better; -1 = not set
    int timesCompleted = 0;
    QDateTime lastCompletedUtc;
};

// Player profile - just level progress
struct PlayerProfile {
    QHash<QString, LevelBest> bestByLevelId;
};

// ProfileStore handles saving/loading
class ProfileStore {
public:
    static QString defaultProfilePath();
    static bool load(PlayerProfile &outProfile, QString *outError = nullptr);
    static bool save(const PlayerProfile &profile, QString *outError = nullptr);
    static void recordLevelResult(PlayerProfile &profile, const QString &levelId, int moves, int gates);
};

#endif
