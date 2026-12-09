#include "DataBase.h"
#include "FileException.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringConverter>
#include <QStringList>
#include <QTextStream>

#include <cstring>
#include <fstream>
#include <stdexcept>

// Имена файлов данных
static const char *SERVERS_FILE   = "servers.dat";
static const char *SERVERS_TEMP   = "servers.tmp";     // вспомогательный файл при удалении
static const char *KNOWLEDGE_FILE = "knowledge.dat";
static const char *KNOWLEDGE_CSV  = "ports_security.csv";

DataBaseWork& DataBaseWork::instance()
{
    static DataBaseWork instance;
    return instance;
}

// Все файлы лежат в той же папке, что и программа (как users.dat)
QString DataBaseWork::filePath(const QString& fileName)
{
    return QCoreApplication::applicationDirPath() + "/" + fileName;
}

// ===== Перевод строк в поля записи и обратно =====

// QString -> поле char[size]. Длинная строка обрезается по целым символам,
// чтобы не разрезать русскую букву (2 байта в UTF-8) пополам.
static void setField(char *dest, size_t size, const QString& text)
{
    QString value = text;
    QByteArray bytes = value.toUtf8();
    while (bytes.size() >= (int)size) {     // нужно место для '\0'
        value.chop(1);
        bytes = value.toUtf8();
    }
    std::memset(dest, 0, size);             // обнуляем, чтобы в файле не было мусора
    std::memcpy(dest, bytes.constData(), bytes.size());
}

// Поле char[size] -> QString
static QString getField(const char *src, size_t size)
{
    return QString::fromUtf8(src, (int)strnlen(src, size));
}

static ServerInfo toServerInfo(const ServerRecord& rec)
{
    ServerInfo info;
    info.id   = rec.id;
    info.name = getField(rec.name, sizeof(rec.name));
    info.ip   = getField(rec.ip,   sizeof(rec.ip));
    info.ping = getField(rec.ping, sizeof(rec.ping));
    return info;
}

// ===== Инициализация =====

void DataBaseWork::init()
{
    // knowledge.dat уже создан — CSV больше не нужен
    QFileInfo knowledge(filePath(KNOWLEDGE_FILE));
    if (knowledge.exists() && knowledge.size() >= (qint64)sizeof(KnowledgeRecord)) {
        return;
    }
    importKnowledgeFromCsv();   // может выбросить FileException
}

// Разбор строки CSV с разделителем «;» (поля могут быть в кавычках)
static QStringList splitCsvLine(const QString& line, QChar sep = ';')
{
    QStringList result;
    QString field;
    bool inQuotes = false;
    for (int i = 0; i < line.size(); ++i) {
        QChar c = line[i];
        if (c == '"') {
            if (inQuotes && i + 1 < line.size() && line[i + 1] == '"') {   // "" внутри кавычек
                field += '"';
                ++i;
            } else {
                inQuotes = !inQuotes;
            }
        } else if (c == sep && !inQuotes) {
            result << field;
            field.clear();
        } else {
            field += c;
        }
    }
    result << field;
    return result;
}

// Создание бинарного файла knowledge.dat из текстового ports_security.csv.
// Каждая строка CSV сразу записывается в файл, без промежуточного массива.
void DataBaseWork::importKnowledgeFromCsv()
{
    // CSV лежит рядом с программой (CMake копирует его в папку build)
    QString csvPath = filePath(KNOWLEDGE_CSV);
    QFile csv(csvPath);
    if (!csv.open(QIODevice::ReadOnly | QIODevice::Text)) {
        throw FileException("Не найден файл базы знаний: " + csvPath.toStdString());
    }

    std::ofstream out(filePath(KNOWLEDGE_FILE).toStdString(),
                      std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        throw FileException("Не удалось создать файл knowledge.dat");
    }

    QTextStream stream(&csv);
    stream.setEncoding(QStringConverter::Utf8);
    stream.readLine();   // первая строка — заголовки, пропускаем

    // Порядок колонок в CSV: Порт;Протокол;Служба;Описание;Риск;Рекомендации
    while (!stream.atEnd()) {
        QString line = stream.readLine();
        if (line.trimmed().isEmpty()) continue;

        QStringList cols = splitCsvLine(line);
        while (cols.size() < 6) cols << "";

        KnowledgeRecord rec;
        setField(rec.port,           sizeof(rec.port),           cols[0]);
        setField(rec.protocol,       sizeof(rec.protocol),       cols[1]);
        setField(rec.service,        sizeof(rec.service),        cols[2]);
        setField(rec.description,    sizeof(rec.description),    cols[3]);
        setField(rec.risk,           sizeof(rec.risk),           cols[4].trimmed());
        setField(rec.recommendation, sizeof(rec.recommendation), cols[5]);

        out.write(reinterpret_cast<const char *>(&rec), sizeof(KnowledgeRecord));
    }
    if (!out) {
        throw FileException("Ошибка записи в файл knowledge.dat");
    }
}

// ===== Сервера =====

int DataBaseWork::nextServerId()
{
    std::ifstream file(filePath(SERVERS_FILE).toStdString(), std::ios::binary);
    int maxId = 0;
    ServerRecord rec;
    while (file.read(reinterpret_cast<char *>(&rec), sizeof(ServerRecord))) {
        if (rec.id > maxId) maxId = rec.id;
    }
    return maxId + 1;   // файла нет — первый id будет 1
}

void DataBaseWork::addServer(const QString& name, const QString& ip)
{
    if (name.toUtf8().size() >= (int)sizeof(ServerRecord::name)) {
        throw std::invalid_argument("Имя сервера слишком длинное");
    }

    ServerRecord rec;
    rec.id = nextServerId();
    setField(rec.name, sizeof(rec.name), name);
    setField(rec.ip,   sizeof(rec.ip),   ip);
    setField(rec.ping, sizeof(rec.ping), "не проверен");

    // Дописываем в конец бинарного файла (если файла нет — он создастся)
    std::ofstream file(filePath(SERVERS_FILE).toStdString(),
                       std::ios::binary | std::ios::app);
    if (!file.is_open()) {
        throw FileException("Не удалось открыть servers.dat для записи");
    }
    file.write(reinterpret_cast<const char *>(&rec), sizeof(ServerRecord));
    if (!file) {
        throw FileException("Ошибка записи в servers.dat");
    }
}

// Удаление без массива: все записи, кроме удаляемой, переписываются
// во вспомогательный файл servers.tmp, который затем заменяет servers.dat
void DataBaseWork::delServer(int id)
{
    QString path = filePath(SERVERS_FILE);
    QString tempPath = filePath(SERVERS_TEMP);

    bool found = false;
    {
        std::ifstream in(path.toStdString(), std::ios::binary);
        if (!in.is_open()) {
            throw FileException("Не удалось открыть servers.dat для чтения");
        }
        std::ofstream out(tempPath.toStdString(), std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            throw FileException("Не удалось создать временный файл servers.tmp");
        }

        ServerRecord rec;
        while (in.read(reinterpret_cast<char *>(&rec), sizeof(ServerRecord))) {
            if (rec.id == id) {
                found = true;      // эту запись пропускаем — она удаляется
                continue;
            }
            out.write(reinterpret_cast<const char *>(&rec), sizeof(ServerRecord));
        }
        if (!out) {
            throw FileException("Ошибка записи во временный файл servers.tmp");
        }
    }   // здесь оба файла закрываются

    if (!found) {
        QFile::remove(tempPath);
        throw std::invalid_argument("Сервер не найден");
    }

    // Заменяем старый файл новым
    if (!QFile::remove(path) || !QFile::rename(tempPath, path)) {
        throw FileException("Не удалось обновить файл servers.dat");
    }
}

// Корректировка одного поля без массива: находим запись в файле
// и перезаписываем её на том же месте
void DataBaseWork::updateServerField(int id, ServerField field, const QString& value)
{
    std::fstream file(filePath(SERVERS_FILE).toStdString(),
                      std::ios::binary | std::ios::in | std::ios::out);
    if (!file.is_open()) {
        throw FileException("Не удалось открыть servers.dat");
    }

    ServerRecord rec;
    std::streamoff pos = 0;   // позиция текущей записи в файле
    while (file.read(reinterpret_cast<char *>(&rec), sizeof(ServerRecord))) {
        if (rec.id == id) {
            switch (field) {
            case ServerField::Name:
                if (value.toUtf8().size() >= (int)sizeof(rec.name)) {
                    throw std::invalid_argument("Имя сервера слишком длинное");
                }
                setField(rec.name, sizeof(rec.name), value);
                break;
            case ServerField::Ip:
                setField(rec.ip, sizeof(rec.ip), value);
                break;
            case ServerField::Ping:
                setField(rec.ping, sizeof(rec.ping), value);
                break;
            }

            file.seekp(pos);   // возвращаемся к началу найденной записи
            file.write(reinterpret_cast<const char *>(&rec), sizeof(ServerRecord));
            if (!file) {
                throw FileException("Ошибка записи в servers.dat");
            }
            return;
        }
        pos += sizeof(ServerRecord);
    }
    throw std::invalid_argument("Сервер не найден");
}

// Чтение и вывод содержимого файла: записи складываются в контейнер std::vector
std::vector<ServerInfo> DataBaseWork::getServers()
{
    std::vector<ServerInfo> servers;
    QString path = filePath(SERVERS_FILE);
    if (!QFileInfo::exists(path)) {
        return servers;   // серверов ещё нет
    }

    std::ifstream file(path.toStdString(), std::ios::binary);
    if (!file.is_open()) {
        throw FileException("Не удалось открыть servers.dat для чтения");
    }
    ServerRecord rec;
    while (file.read(reinterpret_cast<char *>(&rec), sizeof(ServerRecord))) {
        servers.push_back(toServerInfo(rec));
    }
    return servers;
}

// ===== База знаний =====

std::vector<KnowledgeRow> DataBaseWork::getKnowledge()
{
    std::vector<KnowledgeRow> rows;
    std::ifstream file(filePath(KNOWLEDGE_FILE).toStdString(), std::ios::binary);
    if (!file.is_open()) {
        return rows;   // базы знаний нет (не нашёлся CSV) — таблица будет пустой
    }

    KnowledgeRecord rec;
    while (file.read(reinterpret_cast<char *>(&rec), sizeof(KnowledgeRecord))) {
        KnowledgeRow row;
        row.port           = getField(rec.port,           sizeof(rec.port));
        row.protocol       = getField(rec.protocol,       sizeof(rec.protocol));
        row.service        = getField(rec.service,        sizeof(rec.service));
        row.risk           = getField(rec.risk,           sizeof(rec.risk));
        row.description    = getField(rec.description,    sizeof(rec.description));
        row.recommendation = getField(rec.recommendation, sizeof(rec.recommendation));
        rows.push_back(row);
    }
    return rows;
}

// Насколько запись базы знаний подходит к порту:
// 0 — не подходит, 1 — диапазон (5900–5903), 2 — список (1812/1813, 6060, 8001), 3 — ровно этот порт
static int portMatchLevel(QString field, int port)
{
    field.remove(QRegularExpression("\\(.*?\\)"));   // "11211 (UDP)" -> "11211 "
    field.replace(QChar(0x2013), '-');               // длинное тире – в обычный дефис
    field.replace(QChar(0x2014), '-');
    const QStringList parts = field.split(QRegularExpression("[,/]"), Qt::SkipEmptyParts);
    for (QString part : parts) {
        part = part.trimmed();
        if (part.contains('-')) {
            int from = part.section('-', 0, 0).trimmed().toInt();
            int to   = part.section('-', 1, 1).trimmed().toInt();
            if (port >= from && port <= to) return 1;
        } else {
            bool ok = false;
            int value = part.toInt(&ok);
            if (ok && value == port) return parts.size() == 1 ? 3 : 2;
        }
    }
    return 0;
}

// Поиск по ключу (номер порта + протокол) прямо в файле, без массива
PortRisk DataBaseWork::findPortRisk(int port, const QString& protocol)
{
    PortRisk best;
    std::ifstream file(filePath(KNOWLEDGE_FILE).toStdString(), std::ios::binary);
    if (!file.is_open()) {
        return best;   // базы знаний нет — «Нет в базе»
    }

    int bestLevel = 0;
    KnowledgeRecord rec;
    while (file.read(reinterpret_cast<char *>(&rec), sizeof(KnowledgeRecord))) {
        QString risk = getField(rec.risk, sizeof(rec.risk));
        if (risk.isEmpty()) continue;   // общие строки вроде «1–1023» без риска пропускаем
        // протокол должен совпадать: "TCP" входит в "TCP/UDP"
        if (!getField(rec.protocol, sizeof(rec.protocol)).contains(protocol, Qt::CaseInsensitive)) continue;
        int level = portMatchLevel(getField(rec.port, sizeof(rec.port)), port);
        if (level > bestLevel) {        // при равенстве остаётся первая запись в файле
            bestLevel = level;
            best.found = true;
            best.risk = risk;
            best.service = getField(rec.service, sizeof(rec.service));
            best.recommendation = getField(rec.recommendation, sizeof(rec.recommendation));
        }
    }
    return best;
}
