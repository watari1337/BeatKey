#include "beatmapmanager.h"
#include "covermanager.h"
#include "settingsmanager.h"

#include <QtCore/private/qzipreader_p.h>
#include <QtCore/private/qzipwriter_p.h>

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QStandardPaths>
#include <QDebug>
#include <QRegularExpression>
#include <QRandomGenerator>
#include <QBuffer>
#include <QCoreApplication>
#include <QSet>


BeatmapManager& BeatmapManager::instance()
{
    static BeatmapManager s_instance;
    return s_instance;
}

BeatmapManager::BeatmapManager(QObject *parent)
    : QObject(parent)
{
    // Инициализация директории кэша для распакованных аудиофайлов
    QString baseCache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (baseCache.isEmpty()) {
        baseCache = QDir::tempPath() + QStringLiteral("/BeatKey");
    }
    m_cacheDir = baseCache + QStringLiteral("/songs_cache");
    QDir().mkpath(m_cacheDir);
}

QString BeatmapManager::cacheDirectory() const
{
    return m_cacheDir;
}

void BeatmapManager::clearCache()
{
    QDir dir(m_cacheDir);
    if (dir.exists()) {
        dir.removeRecursively();
        dir.mkpath(m_cacheDir);
    }
}

// ============================================================================
// Map Hash Calculation (TZ 4.10.3)
// ============================================================================

QString BeatmapManager::calculateMapHash(const QByteArray &mapJsonBytes, const QByteArray &audioBytes)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(mapJsonBytes);
    hash.addData(audioBytes);
    return QString::fromLatin1(hash.result().toHex());
}

// ============================================================================
// Batch Directory Loading
// ============================================================================

QVector<Beatmap> BeatmapManager::loadAllFromDirectory(const QString &dirPath,
                                                      QStringList *errors,
                                                      QVector<DuplicateBeatmapGroup> *duplicates)
{
    QVector<Beatmap> result;
    if (duplicates) {
        duplicates->clear();
    }

    QDir dir(dirPath);
    if (!dir.exists()) {
        QString err = QStringLiteral("Директория '%1' не найдена.").arg(dirPath);
        qWarning() << "[BeatmapManager]" << err;
        if (errors) errors->append(err);
        return result;
    }

    // Сканируем только файлы с расширением .bkey
    QStringList filters;
    filters << QStringLiteral("*.bkey");
    QFileInfoList fileList = dir.entryInfoList(filters, QDir::Files, QDir::Name);

    QVector<Beatmap> loadedAll;
    loadedAll.reserve(fileList.size());
    QSet<QString> currentDiskPaths;

    for (const QFileInfo &fileInfo : fileList) {
        QString absPath = fileInfo.absoluteFilePath();
        currentDiskPaths.insert(absPath);

        // Проверяем наличие в in-memory кэше и совпадение времени модификации и размера
        auto it = m_cachedBeatmaps.find(absPath);
        if (it != m_cachedBeatmaps.end() &&
            it.value().lastModified == fileInfo.lastModified() &&
            it.value().fileSize == fileInfo.size() &&
            it.value().map.isValid)
        {
            loadedAll.append(it.value().map);
            continue;
        }

        // Кэш отсутствует или файл был изменен на диске - выполняем загрузку
        QString loadError;
        Beatmap map = loadFromFile(absPath, &loadError);
        if (map.isValid) {
            CachedBeatmap cb;
            cb.map = map;
            cb.lastModified = fileInfo.lastModified();
            cb.fileSize = fileInfo.size();
            m_cachedBeatmaps.insert(absPath, cb);
            loadedAll.append(map);
        } else {
            QString fullErrMsg = QStringLiteral("[%1] %2").arg(fileInfo.fileName(), loadError);
            qWarning() << "[BeatmapManager] Ошибка загрузки карты:" << fullErrMsg;
            if (errors) errors->append(fullErrMsg);
        }
    }

    // Удаляем из кэша карты, файлы которых были удалены с диска
    for (auto it = m_cachedBeatmaps.begin(); it != m_cachedBeatmaps.end(); ) {
        if (!currentDiskPaths.contains(it.key())) {
            it = m_cachedBeatmaps.erase(it);
        } else {
            ++it;
        }
    }

    // Проверка уникальности ID карт: оставляем в списке только первую встреченную копию,
    // а все дубликаты с тем же id запоминаем для уведомления пользователя
    result.reserve(loadedAll.size());
    QHash<QString, int> idToResultIdx;
    QHash<QString, int> idToDupGroupIdx;

    for (const Beatmap &map : loadedAll) {
        if (!map.id.isEmpty() && idToResultIdx.contains(map.id)) {
            if (duplicates) {
                int groupIdx = idToDupGroupIdx.value(map.id, -1);
                if (groupIdx < 0) {
                    const Beatmap &keptMap = result[idToResultIdx.value(map.id)];
                    DuplicateBeatmapGroup group;
                    group.mapId = map.id;
                    QString title = keptMap.meta.title.isEmpty() ? QStringLiteral("Без названия") : keptMap.meta.title;
                    QString diff = keptMap.meta.difficultyName;
                    group.mapTitle = diff.isEmpty() ? title : QStringLiteral("%1 [%2]").arg(title, diff);
                    group.keptFilePath = keptMap.bkeyFilePath;
                    group.duplicateFilePaths.append(map.bkeyFilePath);
                    idToDupGroupIdx.insert(map.id, duplicates->size());
                    duplicates->append(group);
                } else {
                    (*duplicates)[groupIdx].duplicateFilePaths.append(map.bkeyFilePath);
                }
            }
            continue;
        }

        if (!map.id.isEmpty()) {
            idToResultIdx.insert(map.id, result.size());
        }
        result.append(map);
    }

    static int s_lastLoadedCount = -1;
    if (s_lastLoadedCount != result.size()) {
        s_lastLoadedCount = result.size();
        qDebug() << "[BeatmapManager] Актуализировано" << result.size() << "карт из" << dirPath;
    }
    return result;
}

QVector<DuplicateBeatmapGroup> BeatmapManager::filterUnpromptedDuplicates(const QVector<DuplicateBeatmapGroup> &groups) const
{
    QVector<DuplicateBeatmapGroup> filtered;
    for (const auto &group : groups) {
        DuplicateBeatmapGroup copy = group;
        copy.duplicateFilePaths.clear();
        for (const QString &path : group.duplicateFilePaths) {
            if (!m_ignoredDuplicatePaths.contains(path)) {
                copy.duplicateFilePaths.append(path);
            }
        }
        if (!copy.duplicateFilePaths.isEmpty()) {
            filtered.append(copy);
        }
    }
    return filtered;
}

void BeatmapManager::markDuplicatesIgnored(const QVector<DuplicateBeatmapGroup> &groups)
{
    for (const auto &group : groups) {
        for (const QString &path : group.duplicateFilePaths) {
            m_ignoredDuplicatePaths.insert(path);
        }
    }
}

int BeatmapManager::removeDuplicateFiles(const QVector<DuplicateBeatmapGroup> &groups, QStringList *errors)
{
    int removedCount = 0;
    for (const auto &group : groups) {
        for (const QString &path : group.duplicateFilePaths) {
            if (QFile::exists(path)) {
                if (QFile::remove(path)) {
                    ++removedCount;
                } else {
                    QString err = QStringLiteral("Не удалось удалить дубликат '%1'.").arg(path);
                    qWarning() << "[BeatmapManager]" << err;
                    if (errors) errors->append(err);
                    continue;
                }
            }
            m_cachedBeatmaps.remove(path);
            m_ignoredDuplicatePaths.remove(path);
        }
    }
    return removedCount;
}

void BeatmapManager::promptAndResolveDuplicates(QWidget *parent, const QVector<DuplicateBeatmapGroup> &duplicates)
{
    QVector<DuplicateBeatmapGroup> unprompted = filterUnpromptedDuplicates(duplicates);
    if (unprompted.isEmpty()) {
        return;
    }

    int totalFiles = 0;
    QStringList previewLines;
    for (const auto &group : unprompted) {
        totalFiles += group.duplicateFilePaths.size();
        for (const QString &dupPath : group.duplicateFilePaths) {
            if (previewLines.size() < 5) {
                previewLines.append(QStringLiteral("%1 (%2)").arg(QFileInfo(dupPath).fileName(), group.mapTitle));
            }
        }
    }

    QString details = previewLines.join(QStringLiteral("\n"));
    if (totalFiles > previewLines.size()) {
        details += QStringLiteral("\n... и еще %1").arg(totalFiles - previewLines.size());
    }

    QString message = QStringLiteral(
        "В папке songs найдены дубликаты карт с одинаковым ID (%1 шт.):\n\n%2\n\n"
        "В списке карт отображается только одна копия каждой карты.\n"
        "Удалить лишние дубликаты с диска, оставив по одной версии?"
    ).arg(totalFiles).arg(details);

    bool shouldDelete = CoverManager::showConfirmDialog(
        parent,
        QStringLiteral("Найдены дубликаты карт"),
        message,
        QStringLiteral("Удалить"),
        QStringLiteral("Не удалять"),
        true
    );

    if (shouldDelete) {
        QStringList removeErrors;
        removeDuplicateFiles(unprompted, &removeErrors);
        if (!removeErrors.isEmpty()) {
            CoverManager::showMediaErrorDialog(
                parent,
                QStringLiteral("Ошибка удаления"),
                removeErrors.join(QStringLiteral("\n"))
            );
        }
    } else {
        markDuplicatesIgnored(unprompted);
    }
}

int BeatmapManager::importAllFromDirectory(const QString &sourceDirPath,
                                           const QString &targetDirPath,
                                           QStringList *errors)
{
    QDir srcDir(sourceDirPath);
    if (!srcDir.exists()) {
        QString err = QStringLiteral("Директория '%1' не найдена.").arg(sourceDirPath);
        qWarning() << "[BeatmapManager]" << err;
        if (errors) errors->append(err);
        return 0;
    }

    QDir targetDir(targetDirPath);
    if (!targetDir.exists()) {
        targetDir.mkpath(QStringLiteral("."));
    }

    int count = 0;
    QDirIterator it(sourceDirPath, QStringList() << QStringLiteral("*.bkey"), QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QString srcPath = it.next();
        QFileInfo srcInfo(srcPath);
        QString destPath = targetDir.filePath(srcInfo.fileName());

        if (QFileInfo(srcPath).canonicalFilePath() == QFileInfo(destPath).canonicalFilePath()) {
            count++;
            continue;
        }

        if (QFile::exists(destPath)) {
            QFile::remove(destPath);
        }

        if (QFile::copy(srcPath, destPath)) {
            count++;
        } else {
            QString err = QStringLiteral("Не удалось скопировать карту '%1' в '%2'.").arg(srcPath, destPath);
            qWarning() << "[BeatmapManager]" << err;
            if (errors) errors->append(err);
        }
    }

    qDebug() << "[BeatmapManager] Импортировано карт:" << count << "из" << sourceDirPath;
    return count;
}


// ============================================================================
// Single File Loading & Validation (TZ 4.10.4)
// ============================================================================

namespace {

/**
 * @brief Безопасное извлечение файла из ZIP-архива с поддержкой кириллицы и различных кодировок.
 *
 * Стандартный QZipReader на платформе Windows имеет известную особенность реализации:
 * имена файлов в архиве декодируются через QString::fromLocal8Bit(raw_bytes), в то время как
 * современные архиваторы (включая QZipWriter) сохраняют имена в кодировке UTF-8.
 * В результате прямой поиск reader.fileData(name) для файлов с кириллицей возвращает пустой массив.
 * Данная функция решает проблему многоступенчатым сопоставлением.
 */
QByteArray extractZipFileData(const QZipReader &reader, const QString &targetName, QString *matchedEntryName = nullptr)
{
    if (targetName.isEmpty()) {
        return QByteArray();
    }

    // 1. Прямая попытка через стандартный fileData (работает для ASCII или совпадающей кодировки)
    QByteArray data = reader.fileData(targetName);
    if (!data.isEmpty()) {
        if (matchedEntryName) *matchedEntryName = targetName;
        return data;
    }

    // 2. Попытка с преобразованием UTF-8 -> Local8Bit (компенсация поведения QZipReader на Windows)
    QString local8BitTarget = QString::fromLocal8Bit(targetName.toUtf8());
    data = reader.fileData(local8BitTarget);
    if (!data.isEmpty()) {
        if (matchedEntryName) *matchedEntryName = local8BitTarget;
        return data;
    }

    // 3. Сканирование fileInfoList() со сравнением очищенных имен и альтернативных кодировок
    const auto fileList = reader.fileInfoList();
    QString targetClean = QFileInfo(targetName).fileName();

    for (const auto &info : fileList) {
        if (!info.isFile) continue;
        QString entryName = QFileInfo(info.filePath).fileName();

        // Точное совпадение имени или полного пути
        if (info.filePath == targetName || entryName == targetName || entryName == targetClean) {
            data = reader.fileData(info.filePath);
            if (!data.isEmpty()) {
                if (matchedEntryName) *matchedEntryName = info.filePath;
                return data;
            }
        }

        // Совпадение без учета регистра
        if (entryName.compare(targetName, Qt::CaseInsensitive) == 0 ||
            entryName.compare(targetClean, Qt::CaseInsensitive) == 0) {
            data = reader.fileData(info.filePath);
            if (!data.isEmpty()) {
                if (matchedEntryName) *matchedEntryName = info.filePath;
                return data;
            }
        }

        // Восстановление оригинального UTF-8, если имя в архиве было прочитано через fromLocal8Bit
        QString decodedAsUtf8 = QString::fromUtf8(info.filePath.toLocal8Bit());
        QString decodedAsUtf8Clean = QFileInfo(decodedAsUtf8).fileName();
        if (decodedAsUtf8 == targetName || decodedAsUtf8Clean == targetClean ||
            decodedAsUtf8.compare(targetName, Qt::CaseInsensitive) == 0 ||
            decodedAsUtf8Clean.compare(targetClean, Qt::CaseInsensitive) == 0) {
            data = reader.fileData(info.filePath);
            if (!data.isEmpty()) {
                if (matchedEntryName) *matchedEntryName = info.filePath;
                return data;
            }
        }

        // Обратная проверка: если имя в архиве было записано в локальной кодировке
        QString decodedFromLocal = QString::fromLocal8Bit(info.filePath.toUtf8());
        if (decodedFromLocal == targetName ||
            decodedFromLocal.compare(targetName, Qt::CaseInsensitive) == 0) {
            data = reader.fileData(info.filePath);
            if (!data.isEmpty()) {
                if (matchedEntryName) *matchedEntryName = info.filePath;
                return data;
            }
        }
    }

    // 4. Резервный поиск по расширению аудиофайла (.mp3, .wav, .ogg)
    QString targetExt = QFileInfo(targetName).suffix().toLower();
    if (targetExt == QStringLiteral("mp3") || targetExt == QStringLiteral("wav") || targetExt == QStringLiteral("ogg")) {
        for (const auto &info : fileList) {
            if (!info.isFile) continue;
            QString ext = QFileInfo(info.filePath).suffix().toLower();
            if (ext == QStringLiteral("mp3") || ext == QStringLiteral("wav") || ext == QStringLiteral("ogg")) {
                data = reader.fileData(info.filePath);
                if (!data.isEmpty()) {
                    if (matchedEntryName) *matchedEntryName = info.filePath;
                    return data;
                }
            }
        }
    }

    // 5. Резервный поиск по расширению обложки (.png, .jpg, .jpeg)
    if (targetExt == QStringLiteral("png") || targetExt == QStringLiteral("jpg") || targetExt == QStringLiteral("jpeg")) {
        for (const auto &info : fileList) {
            if (!info.isFile) continue;
            QString ext = QFileInfo(info.filePath).suffix().toLower();
            if (ext == QStringLiteral("png") || ext == QStringLiteral("jpg") || ext == QStringLiteral("jpeg")) {
                data = reader.fileData(info.filePath);
                if (!data.isEmpty()) {
                    if (matchedEntryName) *matchedEntryName = info.filePath;
                    return data;
                }
            }
        }
    }

    return QByteArray();
}

} // namespace

Beatmap BeatmapManager::loadFromFile(const QString &bkeyFilePath, QString *error)
{
    Beatmap map;
    map.isValid = false;
    map.bkeyFilePath = bkeyFilePath;

    QFileInfo fileInfo(bkeyFilePath);
    if (!fileInfo.exists() || !fileInfo.isFile()) {
        QString err = QStringLiteral("Ошибка валидации карты .bkey: файл '%1' не найден.").arg(bkeyFilePath);
        if (error) *error = err;
        map.errorMessage = err;
        return map;
    }

    // 1. Проверка целостности архива ZIP
    QZipReader reader(bkeyFilePath);
    if (!reader.isReadable()) {
        QString err = QStringLiteral("Ошибка валидации карты .bkey: архив поврежден или не является валидным ZIP.");
        if (error) *error = err;
        map.errorMessage = err;
        return map;
    }

    // 2. Наличие в корне архива файла map.json
    QByteArray mapJsonBytes = extractZipFileData(reader, QStringLiteral("map.json"));
    if (mapJsonBytes.isEmpty()) {
        QString err = QStringLiteral("Ошибка валидации карты .bkey: в корне архива отсутствует файл map.json.");
        if (error) *error = err;
        map.errorMessage = err;
        return map;
    }

    // 3. Синтаксическая корректность JSON и проверка обязательных полей
    QString jsonErr;
    map = Beatmap::fromJson(mapJsonBytes, &jsonErr);
    if (!map.isValid) {
        QString err = QStringLiteral("Ошибка валидации карты .bkey: %1").arg(jsonErr);
        if (error) *error = err;
        map.errorMessage = err;
        return map;
    }

    // Восстанавливаем путь к bkey
    map.bkeyFilePath = bkeyFilePath;

    // 4. Присутствие внутри архива аудиофайла и проверка формата (.mp3, .wav, .ogg)
    QString audioExt = QFileInfo(map.meta.audioFileName).suffix().toLower();
    if (audioExt != QStringLiteral("mp3") && audioExt != QStringLiteral("wav") && audioExt != QStringLiteral("ogg")) {
        QString err = QStringLiteral("Ошибка валидации карты .bkey: поддерживаются аудиоформаты .mp3, .wav, .ogg, получено '%1'.")
                          .arg(map.meta.audioFileName);
        if (error) *error = err;
        map.errorMessage = err;
        map.isValid = false;
        return map;
    }

    QString matchedAudioEntry;
    QByteArray audioBytes = extractZipFileData(reader, map.meta.audioFileName, &matchedAudioEntry);
    if (audioBytes.isEmpty()) {
        QString err = QStringLiteral("Ошибка валидации карты .bkey: внутри архива отсутствует аудиофайл '%1'.")
                          .arg(map.meta.audioFileName);
        if (error) *error = err;
        map.errorMessage = err;
        map.isValid = false;
        return map;
    }

    // Проверка внутренней структуры и корректности аудиопотока
    QString audioValidateErr;
    if (!CoverManager::validateAudioData(audioBytes, audioExt, &audioValidateErr)) {
        QString err = QStringLiteral("Ошибка валидации карты .bkey: аудиофайл '%1' поврежден или имеет некорректный формат (%2).")
                          .arg(map.meta.audioFileName, audioValidateErr);
        if (error) *error = err;
        map.errorMessage = err;
        map.isValid = false;
        return map;
    }

    // 5. Загрузка файла обложки (если есть)
    if (!map.meta.coverFileName.isEmpty()) {
        QByteArray coverBytes = extractZipFileData(reader, map.meta.coverFileName);
        if (!coverBytes.isEmpty()) {
            map.coverImage.loadFromData(coverBytes);
        }
    }

    // 6. Расчет Map Hash (SHA-256) по ТЗ 4.10.3
    QString calculatedHash = calculateMapHash(mapJsonBytes, audioBytes);
    if (map.id.isEmpty()) {
        map.id = calculatedHash;
    }

    // 7. Извлечение аудиофайла в кэш для воспроизведения в AudioManager
    QString songDir = m_cacheDir + QStringLiteral("/") + calculatedHash;
    QDir().mkpath(songDir);

    QString cleanAudioFileName = QFileInfo(map.meta.audioFileName).fileName();
    if (cleanAudioFileName.isEmpty()) {
        cleanAudioFileName = QStringLiteral("audio.") + audioExt;
    }
    QString cachedAudioPath = songDir + QStringLiteral("/") + cleanAudioFileName;

    // Записываем файл в кэш только если его там еще нет
    if (!QFile::exists(cachedAudioPath)) {
        QFile outFile(cachedAudioPath);
        if (outFile.open(QIODevice::WriteOnly)) {
            outFile.write(audioBytes);
            outFile.close();
        } else {
            qWarning() << "[BeatmapManager] Не удалось записать аудиофайл в кэш:" << cachedAudioPath;
        }
    }

    map.extractedAudioPath = cachedAudioPath;
    map.isValid = true;
    return map;
}

// ============================================================================
// Unique Package Path Generation
// ============================================================================

QString BeatmapManager::generateUniqueBkeyPath(const QString &title) const
{
    QString songsDir = QDir(SettingsManager::appDataDir()).filePath(QStringLiteral("songs"));
    QDir().mkpath(songsDir);

    QString sanitized = title.trimmed();
    // Заменяем недопустимые символы файловой системы и пробелы на подчеркивание
    sanitized.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|\\x00-\\x1F]")), QStringLiteral("_"));
    sanitized.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral("_"));

    // Убираем точки и подчеркивания в начале и конце имени
    sanitized.remove(QRegularExpression(QStringLiteral("^[._]+|[._]+$")));

    if (sanitized.isEmpty()) {
        sanitized = QStringLiteral("map");
    }

    QString candidatePath;
    do {
        // Генерируем 6-значную шестнадцатеричную соль (например: a3f89c)
        quint32 randVal = QRandomGenerator::global()->generate() & 0xFFFFFF;
        QString salt = QString::asprintf("%06x", randVal);
        QString fileName = QStringLiteral("%1_%2.bkey").arg(sanitized, salt);
        candidatePath = QDir(songsDir).filePath(fileName);
    } while (QFile::exists(candidatePath));

    return candidatePath;
}

// ============================================================================
// Export Package to .bkey
// ============================================================================

bool BeatmapManager::exportToFile(const QString &outBkeyPath,
                                  Beatmap &beatmap,
                                  const QString &audioSourcePath,
                                  const QString &coverImagePath,
                                  QString *error)
{
    QFileInfo audioInfo(audioSourcePath);
    QString audioExt = audioInfo.suffix().toLower();
    if (!audioInfo.exists() || (audioExt != QStringLiteral("mp3") && audioExt != QStringLiteral("wav") && audioExt != QStringLiteral("ogg"))) {
        QString err = QStringLiteral("Исходный аудиофайл '%1' не найден или не является аудиоформатом (.mp3, .wav, .ogg).")
                          .arg(audioSourcePath);
        if (error) *error = err;
        return false;
    }

    // Глубокая валидация структуры аудиофайла перед экспортом
    QString audioValidateErr;
    if (!CoverManager::validateAudioFile(audioSourcePath, &audioValidateErr)) {
        QString err = QStringLiteral("Аудиофайл '%1' поврежден или не является корректным аудио: %2")
                          .arg(audioSourcePath, audioValidateErr);
        if (error) *error = err;
        return false;
    }

    QFile audioFile(audioSourcePath);
    if (!audioFile.open(QIODevice::ReadOnly)) {
        QString err = QStringLiteral("Не удалось прочитать аудиофайл '%1'.").arg(audioSourcePath);
        if (error) *error = err;
        return false;
    }
    QByteArray audioBytes = audioFile.readAll();
    audioFile.close();

    beatmap.meta.audioFileName = audioInfo.fileName();

    QByteArray coverBytes;
    if (!coverImagePath.isEmpty() && QFile::exists(coverImagePath)) {
        QFile coverFile(coverImagePath);
        if (coverFile.open(QIODevice::ReadOnly)) {
            coverBytes = coverFile.readAll();
            coverFile.close();
            beatmap.meta.coverFileName = QFileInfo(coverImagePath).fileName();
        }
    } else if (!beatmap.coverImage.isNull() && !beatmap.meta.coverFileName.isEmpty()) {
        QBuffer buffer(&coverBytes);
        buffer.open(QIODevice::WriteOnly);
        QString ext = QFileInfo(beatmap.meta.coverFileName).suffix().toLower();
        const char *fmt = (ext == QStringLiteral("png")) ? "PNG" : "JPG";
        beatmap.coverImage.save(&buffer, fmt);
    }

    // Формируем map.json без старого id перед расчетом хеша, чтобы прошлый хеш не влиял на новый
    beatmap.id.clear();
    QByteArray tempJson = beatmap.toJson(true);
    beatmap.id = calculateMapHash(tempJson, audioBytes);
    QByteArray finalJson = beatmap.toJson(true);

    // Записываем архив во временный файл для гарантированной атомарности
    QString tempOutPath = outBkeyPath + QStringLiteral(".tmp");
    if (QFile::exists(tempOutPath)) {
        QFile::remove(tempOutPath);
    }

    QZipWriter writer(tempOutPath);
    if (writer.status() != QZipWriter::NoError) {
        QString err = QStringLiteral("Не удалось создать архив '%1'.").arg(outBkeyPath);
        if (error) *error = err;
        return false;
    }
    writer.setCompressionPolicy(QZipWriter::AutoCompress);

    writer.addFile(QStringLiteral("map.json"), finalJson);
    writer.addFile(beatmap.meta.audioFileName, audioBytes);
    if (!coverBytes.isEmpty() && !beatmap.meta.coverFileName.isEmpty()) {
        writer.addFile(beatmap.meta.coverFileName, coverBytes);
    }

    writer.close();

    if (QFile::exists(outBkeyPath)) {
        QFile::remove(outBkeyPath);
    }
    if (!QFile::rename(tempOutPath, outBkeyPath)) {
        QString err = QStringLiteral("Не удалось сохранить итоговый файл '%1'.").arg(outBkeyPath);
        if (error) *error = err;
        return false;
    }

    beatmap.bkeyFilePath = outBkeyPath;

    // Извлекаем аудиофайл в кэш для предпрослушивания и редактора
    QString songDir = m_cacheDir + QStringLiteral("/") + beatmap.id;
    QDir().mkpath(songDir);
    QString cachedAudioPath = songDir + QStringLiteral("/") + beatmap.meta.audioFileName;
    if (!QFile::exists(cachedAudioPath)) {
        QFile outFile(cachedAudioPath);
        if (outFile.open(QIODevice::WriteOnly)) {
            outFile.write(audioBytes);
            outFile.close();
        }
    }
    beatmap.extractedAudioPath = cachedAudioPath;

    // Обновляем запись карты в памяти кэша менеджера
    QFileInfo savedInfo(outBkeyPath);
    CachedBeatmap cb;
    cb.map = beatmap;
    cb.lastModified = savedInfo.lastModified();
    cb.fileSize = savedInfo.size();
    m_cachedBeatmaps.insert(savedInfo.absoluteFilePath(), cb);

    qDebug() << "[BeatmapManager] Успешно экспортирована карта:" << outBkeyPath;
    return true;
}

void BeatmapManager::invalidateCache()
{
    m_cachedBeatmaps.clear();
}

void BeatmapManager::updateCachedBeatmap(const QString &bkeyFilePath, const Beatmap &beatmap)
{
    QFileInfo fi(bkeyFilePath);
    if (fi.exists()) {
        CachedBeatmap cb;
        cb.map = beatmap;
        cb.lastModified = fi.lastModified();
        cb.fileSize = fi.size();
        m_cachedBeatmaps.insert(fi.absoluteFilePath(), cb);
    }
}
