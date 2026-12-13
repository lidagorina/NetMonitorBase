#include "DataBase.h"
#include "DbException.h"
#include "FileException.h"

#include <QCoreApplication>
#include <QFile>
#include <QSettings>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringConverter>
#include <QStringList>
#include <QTextStream>
#include <QVariant>

#include <stdexcept>

DataBaseWork& DataBaseWork::instance()
{
    static DataBaseWork instance;
    return instance;
}

QString DataBaseWork::filePath(const QString& fileName)
{
    return QCoreApplication::applicationDirPath() + "/" + fileName;
}

void DataBaseWork::exec(QSqlQuery &query)
{
    if (!query.exec()) {
        throw DbException("Ошибка запроса к базе данных: "
                          + query.lastError().text().toStdString());
    }
}

// ===== Подключение =====

void DataBaseWork::init()
{
    // Параметры подключения хранятся в db.ini рядом с программой.
    // Если файла нет — он создаётся со значениями по умолчанию,
    // подходящими для PostgreSQL из docker-compose.yml.
    QSettings settings(filePath("db.ini"), QSettings::IniFormat);
    if (!settings.contains("database/name")) {
        settings.setValue("database/host", "127.0.0.1");
        settings.setValue("database/port", 5433);
        settings.setValue("database/name", "netmonitor");
        settings.setValue("database/user", "netmonitor");
        settings.setValue("database/password", "netmonitor");
        settings.sync();
    }

    if (!QSqlDatabase::isDriverAvailable("QPSQL")) {
        throw DbException("Не найден драйвер PostgreSQL для Qt (QPSQL).\n"
                          "Установите его командой: brew install qt-postgresql");
    }

    m_db = QSqlDatabase::addDatabase("QPSQL");
    m_db.setHostName(settings.value("database/host").toString());
    m_db.setPort(settings.value("database/port").toInt());
    m_db.setDatabaseName(settings.value("database/name").toString());
    m_db.setUserName(settings.value("database/user").toString());
    m_db.setPassword(settings.value("database/password").toString());

    if (!m_db.open()) {
        // без базы программа работать не может — сообщаем об ошибке наверх
        throw DbException("Не удалось подключиться к PostgreSQL:\n"
                          + m_db.lastError().text().toStdString()
                          + "\n\nПроверьте настройки в файле "
                          + filePath("db.ini").toStdString());
    }

    createTables();

    // База знаний пустая — заполняем из CSV (может выбросить FileException)
    QSqlQuery count(m_db);
    count.prepare("SELECT COUNT(*) FROM knowledge");
    exec(count);
    count.next();
    if (count.value(0).toInt() == 0) {
        importKnowledgeFromCsv();
    }
}

void DataBaseWork::createTables()
{
    const char *tables[] = {
        // Пользователь программы: пароль не хранится, только его SHA-256
        "CREATE TABLE IF NOT EXISTS users ("
        "  id    SERIAL PRIMARY KEY,"
        "  login VARCHAR(31) NOT NULL UNIQUE,"
        "  hash  CHAR(64)    NOT NULL)",

        "CREATE TABLE IF NOT EXISTS servers ("
        "  id   SERIAL PRIMARY KEY,"
        "  name VARCHAR(63) NOT NULL,"
        "  ip   VARCHAR(15) NOT NULL,"
        "  ping VARCHAR(31) NOT NULL DEFAULT 'не проверен')",

        "CREATE TABLE IF NOT EXISTS knowledge ("
        "  id             SERIAL PRIMARY KEY,"
        "  port           TEXT NOT NULL,"
        "  protocol       TEXT NOT NULL,"
        "  service        TEXT,"
        "  risk           TEXT,"
        "  description    TEXT,"
        "  recommendation TEXT)"
    };

    // CREATE TABLE выполняем напрямую, без prepare
    for (const char *sql : tables) {
        QSqlQuery query(m_db);
        if (!query.exec(sql)) {
            throw DbException("Не удалось создать таблицу: "
                              + query.lastError().text().toStdString());
        }
    }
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

// Заполнение таблицы knowledge из ports_security.csv
void DataBaseWork::importKnowledgeFromCsv()
{
    // CSV копирует CMake: рядом с программой (на macOS — в Contents/Resources)
#ifdef Q_OS_MACOS
    // В приложении macOS (.app) файлы данных лежат в Contents/Resources
    QString csvPath = QCoreApplication::applicationDirPath() + "/../Resources/ports_security.csv";
#else
    QString csvPath = filePath("ports_security.csv");
#endif
    QFile csv(csvPath);
    if (!csv.open(QIODevice::ReadOnly | QIODevice::Text)) {
        throw FileException("Не найден файл базы знаний: " + csvPath.toStdString());
    }

    QTextStream stream(&csv);
    stream.setEncoding(QStringConverter::Utf8);
    stream.readLine();   // первая строка — заголовки, пропускаем

    // Все строки в одной транзакции: либо загрузятся все, либо ни одной
    m_db.transaction();
    try {
        QSqlQuery query(m_db);
        query.prepare("INSERT INTO knowledge "
                      "(port, protocol, service, description, risk, recommendation) "
                      "VALUES (:port, :protocol, :service, :description, :risk, :recommendation)");

        // Порядок колонок в CSV: Порт;Протокол;Служба;Описание;Риск;Рекомендации
        while (!stream.atEnd()) {
            QString line = stream.readLine();
            if (line.trimmed().isEmpty()) continue;

            QStringList cols = splitCsvLine(line);
            while (cols.size() < 6) cols << "";

            query.bindValue(":port",           cols[0]);
            query.bindValue(":protocol",       cols[1]);
            query.bindValue(":service",        cols[2]);
            query.bindValue(":description",    cols[3]);
            query.bindValue(":risk",           cols[4].trimmed());
            query.bindValue(":recommendation", cols[5]);
            exec(query);
        }
        m_db.commit();
    } catch (...) {
        m_db.rollback();
        throw;
    }
}

// ===== Сервера =====

void DataBaseWork::addServer(const QString& name, const QString& ip)
{
    if (name.size() > 63) {
        throw std::invalid_argument("Имя сервера слишком длинное");
    }

    // Параметризованный запрос: данные пользователя не вставляются в текст SQL
    QSqlQuery query(m_db);
    query.prepare("INSERT INTO servers (name, ip) VALUES (:name, :ip)");
    query.bindValue(":name", name);
    query.bindValue(":ip", ip);
    exec(query);
}

void DataBaseWork::delServer(int id)
{
    QSqlQuery query(m_db);
    query.prepare("DELETE FROM servers WHERE id = :id");
    query.bindValue(":id", id);
    exec(query);
    if (query.numRowsAffected() == 0) {
        throw std::invalid_argument("Сервер не найден");
    }
}

void DataBaseWork::updateServerField(int id, ServerField field, const QString& value)
{
    // Имя колонки выбирается из enum, а не из ввода пользователя
    QString column;
    switch (field) {
    case ServerField::Name:
        if (value.size() > 63) {
            throw std::invalid_argument("Имя сервера слишком длинное");
        }
        column = "name";
        break;
    case ServerField::Ping:
        column = "ping";
        break;
    }

    QSqlQuery query(m_db);
    query.prepare("UPDATE servers SET " + column + " = :value WHERE id = :id");
    query.bindValue(":value", value.left(column == "ping" ? 31 : 63));
    query.bindValue(":id", id);
    exec(query);
    if (query.numRowsAffected() == 0) {
        throw std::invalid_argument("Сервер не найден");
    }
}

// Все сервера в контейнере std::vector
std::vector<ServerInfo> DataBaseWork::getServers()
{
    std::vector<ServerInfo> servers;
    QSqlQuery query(m_db);
    query.prepare("SELECT id, name, ip, ping FROM servers ORDER BY id");
    exec(query);
    while (query.next()) {
        ServerInfo info;
        info.id   = query.value(0).toInt();
        info.name = query.value(1).toString();
        info.ip   = query.value(2).toString();
        info.ping = query.value(3).toString();
        servers.push_back(info);
    }
    return servers;
}

// ===== База знаний =====

std::vector<KnowledgeRow> DataBaseWork::getKnowledge()
{
    std::vector<KnowledgeRow> rows;
    QSqlQuery query(m_db);
    query.prepare("SELECT port, protocol, service, risk, description, recommendation "
                  "FROM knowledge ORDER BY id");
    exec(query);
    while (query.next()) {
        KnowledgeRow row;
        row.port           = query.value(0).toString();
        row.protocol       = query.value(1).toString();
        row.service        = query.value(2).toString();
        row.risk           = query.value(3).toString().trimmed();
        row.description    = query.value(4).toString();
        row.recommendation = query.value(5).toString();
        rows.push_back(row);
    }
    return rows;
}

// Поиск порта в базе знаний.
// В базе у каждой записи один номер порта и один протокол (TCP или UDP),
// а пара «порт + протокол» не повторяется — поэтому ищем точное совпадение.
PortRisk DataBaseWork::findPortRisk(int port, const QString& protocol)
{
    PortRisk result;

    QSqlQuery query(m_db);
    query.prepare("SELECT service, risk, recommendation FROM knowledge "
                  "WHERE port = :port AND protocol = :protocol");
    query.bindValue(":port", QString::number(port));   // колонка port — текст
    query.bindValue(":protocol", protocol.toUpper());  // nmap пишет "tcp", в базе "TCP"
    exec(query);

    if (query.next()) {
        result.found = true;
        result.service = query.value(0).toString();
        result.risk = query.value(1).toString().trimmed();
        result.recommendation = query.value(2).toString();
    }
    return result;   // не нашли — found остаётся false («Нет в базе»)
}
