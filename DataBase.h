#ifndef DATABASE_H
#define DATABASE_H

#include <QString>
#include <vector>

// ===== Записи бинарных файлов =====
// Все записи одного файла имеют одинаковый размер, поэтому файл читается
// по одной записи, а нужную запись можно перезаписать на месте (seekp).
// Строки хранятся в UTF-8 и дополняются нулями до размера поля.

// servers.dat — список серверов
struct ServerRecord {
    int  id;          // уникальный номер сервера (ключ)
    char name[64];    // имя сервера
    char ip[16];      // IPv4: максимум "255.255.255.255" + '\0'
    char ping[32];    // результат последней проверки ping
};

// knowledge.dat — база знаний о портах (создаётся из ports_security.csv)
struct KnowledgeRecord {
    char port[32];
    char protocol[16];
    char service[128];
    char risk[32];
    char description[256];
    char recommendation[384];
};

// Сервер в удобном для программы виде (QString вместо массивов char)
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
enum class ServerField { Name, Ip, Ping };

// Работа с бинарными файлами данных (один объект на всю программу).
// При ошибках выбрасывает FileException (файл) или std::invalid_argument (данные).
class DataBaseWork
{
public:
    static DataBaseWork& instance();

    // При первом запуске создаёт knowledge.dat из ports_security.csv
    void init();

    // ----- Сервера (servers.dat) -----
    void addServer(const QString& name, const QString& ip);   // дописать запись в конец файла
    void delServer(int id);                                    // удалить запись (через временный файл)
    void updateServerField(int id, ServerField field,          // изменить одно поле записи на месте
                           const QString& value);
    std::vector<ServerInfo> getServers();                      // все записи (для таблицы и списка)

    // ----- База знаний (knowledge.dat) -----
    std::vector<KnowledgeRow> getKnowledge();                  // все записи (для сортировки/фильтра)
    PortRisk findPortRisk(int port, const QString& protocol);  // поиск по ключу прямо в файле

private:
    DataBaseWork() = default;

    static QString filePath(const QString& fileName);   // файл рядом с программой
    void importKnowledgeFromCsv();                      // CSV -> knowledge.dat
    int nextServerId();                                 // наибольший id + 1
};

#endif // DATABASE_H
