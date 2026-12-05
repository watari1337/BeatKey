#include "leaderboardmanager.h"
#include "firebaseconfig.h"
#include "settingsmanager.h"

#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QUrlQuery>
#include <QDateTime>
#include <QDebug>
#include <algorithm>

static QString formatNetworkError(QNetworkReply *reply)
{
    int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (httpStatus == 401 || httpStatus == 403) {
        return QStringLiteral("Нет доступа к БД Firebase (%1). Проверьте Rules.").arg(httpStatus);
    }
    if (httpStatus == 404) {
        return QStringLiteral("База Firebase не найдена (404). Проверьте URL.");
    }
    if (httpStatus == 400) {
        return QStringLiteral("Ошибка запроса Firebase (400).");
    }
    if (httpStatus > 0) {
        return QStringLiteral("Ошибка сервера Firebase (%1).").arg(httpStatus);
    }
    return QStringLiteral("Нет сети или ошибка SSL (%1).").arg(reply->errorString());
}

LeaderboardManager& LeaderboardManager::instance()
{
    static LeaderboardManager s_instance;
    return s_instance;
}

LeaderboardManager::LeaderboardManager(QObject *parent)
    : QObject(parent)
    , m_networkManager(new QNetworkAccessManager(this))
    , m_localScoresPath("local_scores.json")
    , m_timeoutMs(5000)
{
    setFirebaseUrl(FirebaseConfig::DEFAULT_DATABASE_URL);
}

LeaderboardManager::~LeaderboardManager()
{
}

void LeaderboardManager::setFirebaseUrl(const QString &url)
{
    m_firebaseUrl = url.trimmed();
    while (m_firebaseUrl.endsWith('/')) {
        m_firebaseUrl.chop(1);
    }
}

QString LeaderboardManager::firebaseUrl() const
{
    return m_firebaseUrl;
}

void LeaderboardManager::setLocalScoresPath(const QString &path)
{
    m_localScoresPath = path;
}

QString LeaderboardManager::localScoresPath() const
{
    return m_localScoresPath;
}

void LeaderboardManager::setTimeoutMs(int timeoutMs)
{
    m_timeoutMs = timeoutMs;
}

int LeaderboardManager::timeoutMs() const
{
    return m_timeoutMs;
}

QUrl LeaderboardManager::makeMapUrl(const QString &mapHash) const
{
    QString base = m_firebaseUrl;
    while (base.endsWith('/')) {
        base.chop(1);
    }
    return QUrl(QString("%1/leaderboards/%2.json").arg(base, mapHash));
}

QUrl LeaderboardManager::makePlayerUrl(const QString &mapHash, const QString &playerId) const
{
    QString base = m_firebaseUrl;
    while (base.endsWith('/')) {
        base.chop(1);
    }
    return QUrl(QString("%1/leaderboards/%2/%3.json").arg(base, mapHash, playerId));
}

QNetworkRequest LeaderboardManager::makeRequest(const QUrl &url) const
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setTransferTimeout(m_timeoutMs);
    return request;
}

void LeaderboardManager::fetchLeaderboard(const QString &mapHash, int limit)
{
    fetchGlobalLeaderboard(mapHash, limit, false);
}

void LeaderboardManager::fetchLocalLeaderboard(const QString &mapHash, int limit)
{
    QList<ScoreRecord> local = loadLocalScores(mapHash);
    if (local.size() > limit) {
        local = local.mid(0, limit);
    }
    emit leaderboardLoaded(mapHash, local, false);
}

void LeaderboardManager::fetchGlobalLeaderboard(const QString &mapHash, int limit, bool forceRefresh)
{
    qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!forceRefresh && m_globalCache.contains(mapHash) && m_cacheTimestamps.contains(mapHash)) {
        if (now - m_cacheTimestamps.value(mapHash) < CACHE_LIFETIME_MS) {
            QList<ScoreRecord> cached = m_globalCache.value(mapHash);
            if (cached.size() > limit) {
                cached = cached.mid(0, limit);
            }
            emit leaderboardLoaded(mapHash, cached, true);
            return;
        }
    }

    if (m_firebaseUrl.isEmpty() || m_firebaseUrl.contains("YOUR-FIREBASE-PROJECT")) {
        emit statusMessage("Firebase URL не настроен. Отображаются локальные результаты.");
        fetchLocalLeaderboard(mapHash, limit);
        return;
    }

    QUrl url = makeMapUrl(mapHash);
    QUrlQuery query;
    query.addQueryItem("orderBy", "\"score\"");
    query.addQueryItem("limitToLast", QString::number(limit));
    url.setQuery(query);

    QNetworkRequest req = makeRequest(url);
    QNetworkReply *reply = m_networkManager->get(req);

    connect(reply, &QNetworkReply::finished, this, [this, reply, mapHash, limit]() {
        handleFetchFinished(reply, mapHash, limit);
    });
}

void LeaderboardManager::handleFetchFinished(QNetworkReply *reply, const QString &mapHash, int limit)
{
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        // Если Firebase отклонил ?orderBy="score" из-за отсутствующего индекса (.indexOn),
        // повторяем запрос без query-параметров и сортируем на клиенте
        if (httpStatus == 400 && reply->request().url().hasQuery()) {
            QUrl plainUrl = makeMapUrl(mapHash);
            QNetworkReply *retryReply = m_networkManager->get(makeRequest(plainUrl));
            connect(retryReply, &QNetworkReply::finished, this, [this, retryReply, mapHash, limit]() {
                handleFetchFinished(retryReply, mapHash, limit);
            });
            return;
        }

        QString friendlyErr = formatNetworkError(reply);
        qWarning() << "LeaderboardManager fetch error:" << friendlyErr << reply->errorString();
        emit networkError(friendlyErr);
        emit statusMessage(friendlyErr);

        // Автономный откат к локальному хранилищу
        QList<ScoreRecord> localRecords = loadLocalScores(mapHash);
        if (localRecords.size() > limit) {
            localRecords = localRecords.mid(0, limit);
        }
        emit leaderboardLoaded(mapHash, localRecords, false);
        return;
    }

    QByteArray rawData = reply->readAll();
    QJsonDocument doc = QJsonDocument::fromJson(rawData);
    QList<ScoreRecord> records;

    if (doc.isObject()) {
        QJsonObject root = doc.object();
        for (auto it = root.begin(); it != root.end(); ++it) {
            if (it.value().isObject()) {
                QJsonObject playerObj = it.value().toObject();
                ScoreRecord rec = ScoreRecord::fromJson(playerObj);
                if (rec.userId.isEmpty()) {
                    rec.userId = it.key();
                }
                if (rec.nickname.isEmpty()) {
                    rec.nickname = it.key();
                }
                records.append(rec);
            }
        }
    }

    // Сортируем записи по убыванию очков (вверху лучший счет)
    std::sort(records.begin(), records.end(), [](const ScoreRecord &a, const ScoreRecord &b) {
        if (a.score != b.score) return a.score > b.score;
        return a.accuracy > b.accuracy;
    });

    m_globalCache[mapHash] = records;
    m_cacheTimestamps[mapHash] = QDateTime::currentMSecsSinceEpoch();

    if (records.size() > limit) {
        records = records.mid(0, limit);
    }

    emit leaderboardLoaded(mapHash, records, true);
}

void LeaderboardManager::submitScore(const QString &mapHash, const ScoreRecord &newRecord)
{
    SettingsManager::instance().ensureUserSecretKey();

    ScoreRecord finalRecord = newRecord;
    finalRecord.userId = SettingsManager::instance().userId();
    QString rawNick = finalRecord.nickname.isEmpty()
                          ? SettingsManager::instance().nickname()
                          : finalRecord.nickname;
    finalRecord.nickname = SettingsManager::sanitizeNickname(rawNick);
    finalRecord.score = qMax(0, finalRecord.score);
    finalRecord.accuracy = qBound(0.0, finalRecord.accuracy, 100.0);
    finalRecord.maxCombo = qMax(0, finalRecord.maxCombo);
    finalRecord.count300 = qMax(0, finalRecord.count300);
    finalRecord.count200 = qMax(0, finalRecord.count200);
    finalRecord.count100 = qMax(0, finalRecord.count100);
    finalRecord.countMiss = qMax(0, finalRecord.countMiss);

    // Всегда фиксируем результат в локальном кэше
    saveLocalScore(mapHash, finalRecord);

    if (m_firebaseUrl.isEmpty() || m_firebaseUrl.contains("YOUR-FIREBASE-PROJECT")) {
        emit statusMessage("Рекорд сохранен локально (Firebase URL не задан).");
        emit scoreSubmitted(true, finalRecord.score, false);
        return;
    }

    // Шаг 1: проверяем текущую запись игрока в сети по его уникальному ID
    QUrl checkUrl = makePlayerUrl(mapHash, finalRecord.userId);
    QNetworkRequest checkReq = makeRequest(checkUrl);
    QNetworkReply *checkReply = m_networkManager->get(checkReq);

    connect(checkReply, &QNetworkReply::finished, this, [this, checkReply, mapHash, finalRecord]() {
        handleCheckBeforeSubmitFinished(checkReply, mapHash, finalRecord);
    });
}

void LeaderboardManager::handleCheckBeforeSubmitFinished(QNetworkReply *reply, const QString &mapHash, const ScoreRecord &newRecord)
{
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        QString friendlyErr = formatNetworkError(reply);
        qWarning() << "LeaderboardManager check error:" << friendlyErr << reply->errorString();
        emit networkError(friendlyErr);
        emit statusMessage(friendlyErr);
        emit scoreSubmitted(true, newRecord.score, false);
        return;
    }

    QByteArray rawData = reply->readAll();
    QString responseStr = QString::fromUtf8(rawData).trimmed();

    // Если запись уже есть, проверяем сохраненный счет
    if (!responseStr.isEmpty() && responseStr != "null") {
        QJsonDocument doc = QJsonDocument::fromJson(rawData);
        if (doc.isObject()) {
            int existingScore = doc.object().value("score").toInt();
            if (newRecord.score <= existingScore) {
                // Новый счет не превышает рекорд — в базе оставляем старый более высокий счет
                emit statusMessage("Рекорд не побит. В рейтинге сохранен текущий лучший результат.");
                emit scoreSubmitted(false, existingScore, true);
                return;
            }
        }
    }

    // Рекорд побит либо новый игрок — отправляем перезапись через PUT по userId
    QUrl putUrl = makePlayerUrl(mapHash, newRecord.userId);
    QNetworkRequest putReq = makeRequest(putUrl);
    QByteArray body = QJsonDocument(newRecord.toJson()).toJson(QJsonDocument::Compact);

    QNetworkReply *putReply = m_networkManager->put(putReq, body);
    connect(putReply, &QNetworkReply::finished, this, [this, putReply, mapHash, newRecord]() {
        handleSubmitPutFinished(putReply, mapHash, newRecord);
    });
}

void LeaderboardManager::handleSubmitPutFinished(QNetworkReply *reply, const QString &mapHash, const ScoreRecord &newRecord)
{
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        QString friendlyErr = formatNetworkError(reply);
        qWarning() << "LeaderboardManager submit error:" << friendlyErr << reply->errorString();
        emit networkError(friendlyErr);
        emit statusMessage(friendlyErr);
        emit scoreSubmitted(true, newRecord.score, false);
        return;
    }

    m_cacheTimestamps.remove(mapHash);
    emit statusMessage("Рекорд успешно зафиксирован в глобальной таблице лидеров!");
    emit scoreSubmitted(true, newRecord.score, true);
}

QList<ScoreRecord> LeaderboardManager::loadLocalScores(const QString &mapHash)
{
    QList<ScoreRecord> list;
    QFile file(m_localScoresPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return list;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (!doc.isObject()) {
        return list;
    }

    QJsonObject root = doc.object();
    if (!root.contains(mapHash) || !root.value(mapHash).isArray()) {
        return list;
    }

    QJsonArray array = root.value(mapHash).toArray();
    for (const QJsonValue &val : array) {
        if (val.isObject()) {
            list.append(ScoreRecord::fromJson(val.toObject()));
        }
    }

    std::sort(list.begin(), list.end(), [](const ScoreRecord &a, const ScoreRecord &b) {
        return a.score > b.score;
    });

    return list;
}

bool LeaderboardManager::saveLocalScore(const QString &mapHash, const ScoreRecord &record)
{
    QFile file(m_localScoresPath);
    QJsonObject root;

    if (file.exists() && file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        file.close();
        if (doc.isObject()) {
            root = doc.object();
        }
    }

    QJsonArray mapArray = root.value(mapHash).toArray();
    bool playerFound = false;
    QJsonArray updatedArray;

    for (const QJsonValue &val : mapArray) {
        if (val.isObject()) {
            QJsonObject obj = val.toObject();
            QString entryUserId = obj.value("userId").toString();
            QString entryNick = obj.value("nickname").toString();
            bool isSamePlayer = (!record.userId.isEmpty() && !entryUserId.isEmpty())
                                ? (entryUserId == record.userId)
                                : (entryNick == record.nickname);
            if (isSamePlayer) {
                playerFound = true;
                int currentScore = obj.value("score").toInt();
                if (record.score > currentScore) {
                    updatedArray.append(record.toJson());
                } else {
                    updatedArray.append(obj); // Сохраняем лучший
                }
            } else {
                updatedArray.append(obj);
            }
        }
    }

    if (!playerFound) {
        updatedArray.append(record.toJson());
    }

    // Сортировка перед записью
    QList<ScoreRecord> list;
    for (const QJsonValue &v : updatedArray) {
        list.append(ScoreRecord::fromJson(v.toObject()));
    }
    std::sort(list.begin(), list.end(), [](const ScoreRecord &a, const ScoreRecord &b) {
        if (a.score != b.score) return a.score > b.score;
        return a.accuracy > b.accuracy;
    });

    QJsonArray sortedArray;
    for (const ScoreRecord &r : list) {
        sortedArray.append(r.toJson());
    }

    root[mapHash] = sortedArray;

    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        qWarning() << "LeaderboardManager: не удалось открыть файл для записи" << m_localScoresPath;
        return false;
    }

    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.close();
    return true;
}

void LeaderboardManager::clearLocalScores()
{
    QFile file(m_localScoresPath);
    if (file.exists()) {
        file.remove();
    }
}

ScoreRecord LeaderboardManager::findUserRecord(const QList<ScoreRecord> &records, const QString &userId, const QString &nickname)
{
    for (const auto &r : records) {
        if (!userId.isEmpty() && r.userId == userId) {
            return r;
        }
    }
    if (!nickname.isEmpty()) {
        for (const auto &r : records) {
            if (r.nickname == nickname) {
                return r;
            }
        }
    }
    return ScoreRecord();
}
