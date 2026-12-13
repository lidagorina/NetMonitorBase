#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTableView>
#include <QLineEdit>
#include <QPushButton>
#include<QLabel>


class QListWidget;
class QStackedWidget;
class QSortFilterProxyModel;
class QComboBox;
class QTableWidget;
class QProcess;
class QButtonGroup;
class QStandardItemModel;
class QStandardItem;

// Главное окно: боковое меню слева, карточка с экранами справа
class MainWindow : public QMainWindow
{
public:
    explicit MainWindow(const QString &login, QWidget *parent = nullptr);

private slots:
    void OnAddServer();
    void OnDelServer();
    void OnServerEdited(QStandardItem *item);   // правка ячейки таблицы серверов
    void OnPingServer();
    void OnScanServer();
    void OnScanFinished();      // nmap закончил — разбираем результат
    void OnExportPorts();       // кнопка «Экспорт CSV»
    void OnPortDoubleClicked(int row);  // двойной клик -> база знаний
    void OnChangePassword();
    void OnDeleteUser();        // кнопка «Удалить пользователя»

private:
    QWidget *createServersPage();
    QWidget *createProfilePage();
    QWidget *createPortsPage();
    QWidget *createKnowledgePage();
    void loadServersTable();   // прочитать сервера из базы в таблицу



    // Вспомогательные функции для одинакового оформления
    static QWidget *createHeader(const QString &title);
    static QWidget *createRow(const QString &icon, const QString &text, const QString &rightText);
    static void addRow(QListWidget *list, QWidget *row);
    static void setupTableView(QTableView *view);

    // Порты
    void reloadServerCombo();                 // обновить список серверов
    static QString findNmap();                // где лежит nmap
    void parseNmapXml(const QByteArray &xml); // заполнить таблицу из XML nmap
    void setScanStatus(const QString &text);

    // База знаний: сортировка и фильтр
    void fillKnowledgeTable();      // заполнить таблицу с учётом сортировки и фильтра
    void updateKnowledgeCount();    // «Найдено: N из M»

    

    QStackedWidget *m_pages;

    
    QStandardItemModel* m_servers_model = nullptr;   // данные таблицы серверов (из PostgreSQL)
    QTableView* m_view = nullptr;
    // QLabel *test_text = nullptr;

    QStandardItemModel* m_knowledge_model = nullptr;   // данные для таблицы базы знаний
    QTableView* m_knowledge_view = nullptr;
    QSortFilterProxyModel* m_knowledge_proxy = nullptr;
    QLineEdit* m_knowledge_search = nullptr;
    QComboBox* m_knowledge_sort = nullptr;     // «Сортировать по: ...»
    QComboBox* m_knowledge_risk = nullptr;     // «Риск: все / Критический / ...»
    QLabel* m_knowledge_count = nullptr;       // «Найдено: N из M»
    int m_knowledge_total = 0;                 // сколько всего записей в базе
    QLineEdit* nameEdit = nullptr;
    QLineEdit* ipEdit = nullptr;
    // ----- Страница «Профиль» -----
    QString m_login;                          // кто вошёл в программу
    QLineEdit* oldPasswordEdit = nullptr;     // текущий пароль
    QLineEdit* passwordEdit = nullptr;        // новый пароль
    QLineEdit* repeatPasswordEdit = nullptr;  // повтор нового пароля
    // QLineEdit* ipScanEdit = nullptr;

    // ----- Страница «Порты» -----
    QButtonGroup* m_navGroup = nullptr;      // кнопки бокового меню
    QComboBox* m_serverCombo = nullptr;      // сервер (можно ввести IP вручную)
    QComboBox* m_modeCombo = nullptr;        // режим сканирования
    QLineEdit* m_customPorts = nullptr;      // «22,80,443» для режима «Свои порты»
    QPushButton* m_scanButton = nullptr;
    QLabel* m_scanStatus = nullptr;          // «Сканирование…» / «Скан завершён»
    QLabel* m_lblOpen = nullptr;             // сводка
    QLabel* m_lblCrit = nullptr;
    QLabel* m_lblHigh = nullptr;
    QLabel* m_lblVerdict = nullptr;
    QTableWidget* m_portsTable = nullptr;
    QProcess* m_scanProcess = nullptr;
    QString m_scanTarget;                    // какой IP сканировали
    
};

#endif // MAINWINDOW_H
