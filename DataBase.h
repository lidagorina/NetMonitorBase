#ifndef DATABASE_H
#define DATABASE_H

#include <QString>
#include <QSqlDatabase>
#include <vector>

class QSqlQuery;

// Сервер в удобном для программы виде
struct ServerInfo {
    int id = 0;
    QString name;
    QString ip;
    QString ping;
};

// Информация о порте из базы знаний (для страницы «Порты»)
struct PortRisk {
    bool found = false;      // нашли ли порт в базе
    QString risk;            // Критический / Высокий / Средний / Низкий
    QString service;         // служба из базы
    QString recommendation;  // рекомендация из базы
};

// Одна строка базы знаний (для сортировки и фильтрации на странице «База знаний»)
struct KnowledgeRow {
    QString port;
    QString protocol;
    QString service;
    QString risk;
    QString description;
    QString recommendation;
};

// Поля сервера, которые можно изменить по отдельности
enum class ServerField { Name, Ping };

// Работа с базой данных PostgreSQL (один объект на всю программу).
// Таблицы: users (пользователь), servers (сервера), knowledge (база знаний).
// При ошибках выбрасывает DbException (база) или std::invalid_argument (данные).
class DataBaseWork
{
public:
    static DataBaseWork& instance();

    // Подключение к PostgreSQL по настройкам из db.ini и создание таблиц.
    // При первом запуске заполняет knowledge из ports_security.csv
    // (если CSV нет — FileException, но база при этом уже работает).
    void init();

    // Выполнить подготовленный запрос; при ошибке — DbException.
    // Используется и в классе Auth.
    static void exec(QSqlQuery &query);

    // ----- Сервера -----
    void addServer(const QString& name, const QString& ip);
    void delServer(int id);
    void updateServerField(int id, ServerField field, const QString& value);
    std::vector<ServerInfo> getServers();

    // ----- База знаний -----
    std::vector<KnowledgeRow> getKnowledge();
    PortRisk findPortRisk(int port, const QString& protocol);

private:
    DataBaseWork() = default;

    static QString filePath(const QString& fileName);   // файл рядом с программой
    void createTables();
    void importKnowledgeFromCsv();

    QSqlDatabase m_db;
};

#endif // DATABASE_H
