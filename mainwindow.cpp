#include "mainwindow.h"

#include <QDebug>
#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QApplication>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QStyle>
#include <QVBoxLayout>
#include <QTimer>
#include <QHeaderView>
#include <QSortFilterProxyModel> //
#include <QProcess>
#include "DataBase.h"
#include "Auth.h"
#include <stdexcept>

// для страницы «Порты»
#include <QComboBox>
#include <QTableWidget>
#include <QXmlStreamReader>
#include <QStandardPaths>
#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QRegularExpression>
#include <QColor>

// для сортировки и фильтра базы знаний
#include <QStandardItemModel>
#include <vector>
#include <algorithm>






MainWindow::MainWindow(const QString &login, QWidget *parent)
    : QMainWindow(parent), m_login(login)
{
    setWindowTitle("NetMonitor");
    resize(900, 600);

    // ----- Экраны -----
    m_pages = new QStackedWidget;
    m_pages->addWidget(createServersPage());
    m_pages->addWidget(createPortsPage());
    m_pages->addWidget(createKnowledgePage());
    m_pages->addWidget(createProfilePage());

    // Карточка с закруглёнными углами, внутри — экраны
    QFrame *card = new QFrame;
    card->setObjectName("card");
    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(4, 4, 4, 4);
    cardLayout->addWidget(m_pages);

    // ----- Боковое меню -----
    QVBoxLayout *menu = new QVBoxLayout;
    menu->setSpacing(10);
    // QButtonGroup *group = new QButtonGroup(this);   // только одна кнопка нажата
    m_navGroup = new QButtonGroup(this);   // только одна кнопка нажата
    const QIcon folderIcon = style()->standardIcon(QStyle::SP_DirIcon);
    const char *titles[] = { "Сервера", "Порты", "База знаний", "Профиль" };

    for (int i = 0; i < 4; ++i) {
        QPushButton *button = new QPushButton(folderIcon, QString::fromUtf8(titles[i]));
        button->setProperty("role", "nav");
        button->setCheckable(true);
        button->setMinimumWidth(130);
        // group->addButton(button);
        m_navGroup->addButton(button, i);   // i — номер страницы
        menu->addWidget(button);
        connect(button, &QPushButton::clicked, [this, i]() {
            m_pages->setCurrentIndex(i);
            if (i == 1) reloadServerCombo();   // на «Портах» обновляем список серверов
        });
        if (i == 0) {
            button->setChecked(true);
        }
    }
    menu->addStretch();

    QWidget *central = new QWidget;
    QHBoxLayout *layout = new QHBoxLayout(central);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(12);
    layout->addLayout(menu);
    layout->addWidget(card, 1);
    setCentralWidget(central);

    // if (!initDatabase()) {
    //     QMessageBox::critical(this, "Ошибка БД", "Не удалось инициализировать SQLite.");
    //     return;
    // }
}


// ===== Экран Профиль =====
QWidget *MainWindow::createProfilePage()
{
    QWidget *page = new QWidget;
    QLabel *userLabel = new QLabel("Пользователь: " + m_login);
    QLabel *hint = new QLabel("Вы можете сменить пароль!");
    hint->setProperty("role", "hint");

    // Три поля: текущий пароль, новый и его повтор
    auto makePasswordEdit = [](const QString &placeholder) {
        QLineEdit *edit = new QLineEdit;
        edit->setEchoMode(QLineEdit::Password);
        edit->setPlaceholderText(placeholder);
        edit->setClearButtonEnabled(true);    // крестик для очистки поля
        return edit;
    };
    oldPasswordEdit    = makePasswordEdit("Текущий пароль");
    passwordEdit       = makePasswordEdit("Новый пароль (не короче 4 символов)");
    repeatPasswordEdit = makePasswordEdit("Повторите новый пароль");

    QPushButton *passwordButton = new QPushButton(QString::fromUtf8("\u2713  Изменить пароль"));
    passwordButton->setProperty("role", "primary");

    connect(passwordButton, &QPushButton::clicked, this, &MainWindow::OnChangePassword);
    // Enter в последнем поле — то же, что нажать кнопку
    connect(repeatPasswordEdit, &QLineEdit::returnPressed, this, &MainWindow::OnChangePassword);

    // Удаление пользователя — красная кнопка, отдельно от смены пароля
    QPushButton *deleteButton = new QPushButton(QString::fromUtf8("\u2715  Удалить пользователя"));
    deleteButton->setProperty("role", "danger");
    connect(deleteButton, &QPushButton::clicked, this, &MainWindow::OnDeleteUser);

    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(12);
    layout->addWidget(createHeader("Профиль"));
    layout->addStretch();
    layout->addWidget(userLabel);
    layout->addWidget(hint);
    layout->addWidget(oldPasswordEdit);
    layout->addWidget(passwordEdit);
    layout->addWidget(repeatPasswordEdit);
    layout->addWidget(passwordButton, 0, Qt::AlignRight);
    layout->addStretch();
    layout->addWidget(deleteButton, 0, Qt::AlignRight);
    return page;
}

void MainWindow::OnChangePassword()
{
    // Пароль не обрезаем (trimmed): при входе пробелы тоже не обрезаются
    QString oldPassword = oldPasswordEdit->text();
    QString newPassword = passwordEdit->text();
    QString repeat      = repeatPasswordEdit->text();

    if (oldPassword.isEmpty() || newPassword.isEmpty() || repeat.isEmpty()) {
        QMessageBox::warning(this, "Внимание", "Заполните все поля.");
        return;
    }
    if (newPassword != repeat) {
        QMessageBox::warning(this, "Внимание", "Новые пароли не совпадают.");
        repeatPasswordEdit->clear();
        repeatPasswordEdit->setFocus();
        return;
    }

    try {
        Auth::changePassword(m_login, oldPassword, newPassword);
        QMessageBox::information(this, "Готово", "Пароль успешно изменён.");
        oldPasswordEdit->clear();
        passwordEdit->clear();
        repeatPasswordEdit->clear();
    } catch (const std::invalid_argument &e) {
        // неверный текущий пароль, короткий новый и т.п.
        QMessageBox::warning(this, "Ошибка ввода", QString::fromStdString(e.what()));
    } catch (const std::runtime_error &e) {
        // ошибка при работе с базой данных
        QMessageBox::critical(this, "Ошибка базы данных", QString::fromStdString(e.what()));
    }
}



void MainWindow::OnDeleteUser()
{
    // 1. Подтверждение
    auto answer = QMessageBox::question(this, "Удаление пользователя",
        QString("Удалить пользователя «%1»?\n\n"
                "Программа закроется. При следующем запуске "
                "нужно будет создать нового пользователя.").arg(m_login),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }

    // 2. Пароль — чтобы удалить мог только сам пользователь
    bool ok = false;
    QString password = QInputDialog::getText(this, "Удаление пользователя",
                                             "Введите пароль для подтверждения:",
                                             QLineEdit::Password, QString(), &ok);
    if (!ok) {
        return;   // нажали «Отмена»
    }

    // 3. Удаление
    try {
        Auth::deleteUser(m_login, password);
    } catch (const std::invalid_argument &e) {
        QMessageBox::warning(this, "Ошибка ввода", QString::fromStdString(e.what()));
        return;
    } catch (const std::runtime_error &e) {
        QMessageBox::critical(this, "Ошибка базы данных", QString::fromStdString(e.what()));
        return;
    }

    QMessageBox::information(this, "Готово", "Пользователь удалён. Программа будет закрыта.");
    QApplication::quit();
}



// ===== Экран «Сервер» =====
QWidget *MainWindow::createServersPage()
{
    QWidget *page = new QWidget;

    // Модель таблицы: данные читаются из таблицы servers в PostgreSQL
    m_servers_model = new QStandardItemModel(0, 4, this);
    m_servers_model->setHorizontalHeaderLabels({ "ID", "Имя сервера", "IP", "Ping" });
    // Пользователь изменил ячейку — сразу записываем поле в базу
    connect(m_servers_model, &QStandardItemModel::itemChanged, this, &MainWindow::OnServerEdited);

    // Таблица отображения (View)
    m_view = new QTableView(this);
    m_view->setModel(m_servers_model);
    setupTableView(m_view);
    m_view->hideColumn(0);
    loadServersTable();
    

    ipEdit = new QLineEdit;
    ipEdit->setPlaceholderText("IP: 0.0.0.0");
    ipEdit->setClearButtonEnabled(true);    // крестик для очистки поля

    nameEdit = new QLineEdit;
    nameEdit->setPlaceholderText("Name: Home server");
    nameEdit->setClearButtonEnabled(true);

    // QPushButton *addButton = new QPushButton(QString::fromUtf8("\u2191  Добавить"));
    // addButton->setProperty("role", "primary");

    // QPushButton *delButton = new QPushButton(QString::fromUtf8("\u2191  Удалить"));
    // delButton->setProperty("role", "primary");

    QPushButton *addButton = new QPushButton(QString::fromUtf8("\uFF0B  Добавить"));  
    addButton->setProperty("role", "primary");

    QPushButton *delButton = new QPushButton(QString::fromUtf8("\u2715  Удалить"));
    delButton->setProperty("role", "danger");

    QPushButton *pingButton = new QPushButton(QString::fromUtf8("\uFF0B  Ping"));  
    pingButton->setProperty("role", "primary");


    //  кнопка добавляет строку с введённым IP в список
    connect(addButton, &QPushButton::clicked,this, &MainWindow::OnAddServer);
    connect(delButton, &QPushButton::clicked,this, &MainWindow::OnDelServer);
    connect(pingButton, &QPushButton::clicked,this, &MainWindow::OnPingServer);

    QHBoxLayout *bottom = new QHBoxLayout;
    bottom->setSpacing(10);
    bottom->addWidget(ipEdit, 1);
    bottom->addWidget(nameEdit, 1);
    bottom->addWidget(addButton);
    bottom->addWidget(delButton);

    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(12);
    layout->addWidget(createHeader("Сервер"));
    layout->addWidget(m_view, 1);
    layout->addWidget(pingButton);
    layout->addLayout(bottom);
    return page;
}

// Проверка IPv4-адреса: четыре числа 0..255 через точку
static bool isValidIp(const QString &ip)
{
    if (ip.size() > 15) return false;
    const QStringList parts = ip.split('.');
    if (parts.size() != 4) return false;
    for (const QString &part : parts) {
        bool ok = false;
        const int value = part.toInt(&ok);
        if (!ok || part.isEmpty() || part.size() > 3 || value < 0 || value > 255) return false;
    }
    return true;
}

// Чтение серверов из базы и вывод в таблицу
void MainWindow::loadServersTable()
{
    std::vector<ServerInfo> servers;
    try {
        servers = DataBaseWork::instance().getServers();
    } catch (const std::runtime_error &e) {
        QMessageBox::critical(this, "Ошибка базы данных", QString::fromStdString(e.what()));
    }

    m_servers_model->removeRows(0, m_servers_model->rowCount());
    for (const ServerInfo &server : servers) {
        auto *idItem   = new QStandardItem(QString::number(server.id));
        auto *ipItem   = new QStandardItem(server.ip);
        auto *pingItem = new QStandardItem(server.ping);
        idItem->setEditable(false);     // вручную меняется только имя сервера
        ipItem->setEditable(false);
        pingItem->setEditable(false);
        m_servers_model->appendRow({ idItem,
                                     new QStandardItem(server.name),
                                     ipItem,
                                     pingItem });
    }
}

void MainWindow::OnAddServer()
{
    QString name = nameEdit->text().trimmed();
    QString ip = ipEdit->text().trimmed();

    if (name.isEmpty() || ip.isEmpty()) {
        QMessageBox::warning(this, "Внимание", "Заполните все поля перед добавлением.");
        return;
    }
    if (!isValidIp(ip)) {
        QMessageBox::warning(this, "Внимание", "Некорректный ip адрес.");
        return;
    }

    try {
        DataBaseWork::instance().addServer(name, ip);
    } catch (const std::invalid_argument &e) {
        QMessageBox::warning(this, "Ошибка ввода", QString::fromStdString(e.what()));
        return;
    } catch (const std::runtime_error &e) {
        QMessageBox::critical(this, "Ошибка базы данных", QString::fromStdString(e.what()));
        return;
    }

    ipEdit->clear();
    nameEdit->clear();
    loadServersTable();
    reloadServerCombo();
}

void MainWindow::OnDelServer()
{
    QModelIndexList selectedRows = m_view->selectionModel()->selectedRows();
    if (selectedRows.isEmpty()) {
        QMessageBox::information(this, "Инфо", "Выберите строку для удаления.");
        return;
    }

    // Сначала запоминаем id выбранных серверов, потом удаляем их из базы
    std::vector<int> ids;
    for (const auto &index : selectedRows) {
        ids.push_back(m_servers_model->item(index.row(), 0)->text().toInt());
    }

    try {
        for (int id : ids) {
            DataBaseWork::instance().delServer(id);
        }
    } catch (const std::exception &e) {
        QMessageBox::critical(this, "Ошибка", QString::fromStdString(e.what()));
    }

    loadServersTable();
    reloadServerCombo();
}

// Пользователь отредактировал имя сервера прямо в таблице — меняем это поле в базе
void MainWindow::OnServerEdited(QStandardItem *item)
{
    const int column = item->column();
    if (column != 1) {
        return;   // id, IP и ping вручную не меняются
    }
    QStandardItem *idItem = m_servers_model->item(item->row(), 0);
    if (!idItem) return;

    const int id = idItem->text().toInt();
    const QString value = item->text().trimmed();

    try {
        if (value.isEmpty()) {
            throw std::invalid_argument("Поле не может быть пустым");
        }
        DataBaseWork::instance().updateServerField(id, ServerField::Name, value);
        reloadServerCombo();
        return;
    } catch (const std::invalid_argument &e) {
        QMessageBox::warning(this, "Ошибка ввода", QString::fromStdString(e.what()));
    } catch (const std::runtime_error &e) {
        QMessageBox::critical(this, "Ошибка базы данных", QString::fromStdString(e.what()));
    }

    // Ошибка — возвращаем в таблицу то, что записано в базе.
    // Через QTimer: перезаполнять модель прямо внутри её сигнала нельзя.
    QTimer::singleShot(0, this, &MainWindow::loadServersTable);
}

void MainWindow::OnPingServer()
{
    QModelIndexList selectedRows = m_view->selectionModel()->selectedRows();
    if (selectedRows.isEmpty()) {
        QMessageBox::information(this, "Инфо", "Выберите строку для проверки Ping.");
        return;
    }

    for (const auto &index : selectedRows) {
        const int id = m_servers_model->item(index.row(), 0)->text().toInt();
        const QString ip = m_servers_model->item(index.row(), 2)->text();

        auto *process = new QProcess(this);
        connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, [this, process, id](int, QProcess::ExitStatus exitStatus) {
            QString ping = "нет доступа";
            if (exitStatus == QProcess::NormalExit) {
                const QString output = QString::fromLocal8Bit(process->readAllStandardOutput());
#ifdef Q_OS_WIN
                // Windows: "time=12ms TTL=57" или по-русски "время=12мс TTL=57" (и "<1ms")
                static const QRegularExpression timeRx("[=<]\\s*([0-9]+(?:[.,][0-9]+)?)\\s*\\S*\\s+TTL=");
                const QRegularExpressionMatch m = timeRx.match(output);
                if (m.hasMatch()) {
                    ping = m.captured(1);
                }
#else
                if (output.contains("time=")) {
                    ping = output.section("time=", 1, 1).section(" ", 0, 0);
                }
#endif
            }
            process->deleteLater();

            // Сохраняем результат в поле ping записи сервера
            try {
                DataBaseWork::instance().updateServerField(id, ServerField::Ping, ping);
            } catch (const std::exception &e) {
                qDebug() << e.what();   // например, сервер удалили, пока шёл ping
                return;
            }

            // Обновляем ячейку в таблице (строку ищем по id — строки могли сдвинуться)
            for (int row = 0; row < m_servers_model->rowCount(); ++row) {
                if (m_servers_model->item(row, 0)->text().toInt() == id) {
                    m_servers_model->item(row, 3)->setText(ping);
                }
            }
        });
        // Один пакет, ожидание ответа 2 секунды — флаги у каждой ОС свои
#if defined(Q_OS_WIN)
        process->start("ping", QStringList() << "-n" << "1" << "-w" << "2000" << ip);   // мс
#elif defined(Q_OS_MACOS)
        process->start("ping", QStringList() << "-c" << "1" << "-W" << "2000" << ip);   // мс
#else
        process->start("ping", QStringList() << "-c" << "1" << "-W" << "2" << ip);      // секунды
#endif
    }
}



// ===== Экран «Порты» =====
// Цвета строк по уровню риска (как на макете)
static QColor riskBackground(const QString &risk)
{
    if (risk == "Критический") return QColor("#FCEBEB");
    if (risk == "Высокий")     return QColor("#FAEEDA");
    if (risk == "Средний")     return QColor("#FDF6E3");
    if (risk == "Низкий")      return QColor("#F2F8EA");
    return QColor();   // нет в базе — обычный фон
}
static QColor riskForeground(const QString &risk)
{
    if (risk == "Критический") return QColor("#791F1F");
    if (risk == "Высокий")     return QColor("#633806");
    if (risk == "Средний")     return QColor("#854F0B");
    if (risk == "Низкий")      return QColor("#27500A");
    return QColor("#3F4948");
}
// Плашка сводки: подпись сверху, крупное значение снизу
static void setMetric(QLabel *label, const QString &title, const QString &value,
                      const QString &bg, const QString &fg)
{
    label->setText(QString("<span style='font-size:11px; color:%3'>%1</span><br>"
                           "<span style='font-size:18px; color:%3'>%2</span>")
                       .arg(title, value, fg));
    label->setStyleSheet(QString("QLabel { background:%1; border-radius:8px; padding:8px 10px; }").arg(bg));
}

QWidget *MainWindow::createPortsPage()
{
    QWidget *page = new QWidget;

    // QLineEdit *ipScanEdit = new QLineEdit;
    // ipScanEdit->setPlaceholderText("IP: 0.0.0.0");
    // ipScanEdit->setClearButtonEnabled(true);

    // QPushButton *scanButton = new QPushButton("Сканировать");///////
    // scanButton->setProperty("role", "primary");

    // connect(scanButton, &QPushButton::clicked,this, &MainWindow::OnScanServer);
    // connect(scanButton, &QPushButton::clicked, [page]() {
    //     QMessageBox::information(page, "Порты", "Сканирование добавим следующим шагом");
    // });

    // --- Верхняя строка: сервер, режим, кнопка ---
    m_serverCombo = new QComboBox;
    m_serverCombo->setEditable(true);                       // можно вписать IP руками
    m_serverCombo->lineEdit()->setPlaceholderText("IP: 0.0.0.0");
    m_serverCombo->setMinimumWidth(220);
    reloadServerCombo();
    m_modeCombo = new QComboBox;
    m_modeCombo->addItem("Быстрый (топ-100)",   QStringList{ "-F" });
    m_modeCombo->addItem("Обычный (топ-1000)",  QStringList{});      // режим nmap по умолчанию
    m_modeCombo->addItem("Полный (все 65535)",  QStringList{ "-p-" });
    m_modeCombo->addItem("Свои порты",          QStringList{});
    m_modeCombo->setCurrentIndex(1);
    m_customPorts = new QLineEdit;
    m_customPorts->setPlaceholderText("22,80,443 или 1-1024");
    m_customPorts->setVisible(false);
    connect(m_modeCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        m_customPorts->setVisible(index == 3);
    });
    m_scanButton = new QPushButton(QString::fromUtf8("◎  Сканировать"));
    m_scanButton->setProperty("role", "primary");
    connect(m_scanButton, &QPushButton::clicked, this, &MainWindow::OnScanServer);



    QHBoxLayout *top = new QHBoxLayout;
    // top->setSpacing(10);
    // top->addWidget(ipScanEdit, 1);
    // top->addWidget(scanButton);

    // QListWidget *list = new QListWidget;
    // addRow(list, createRow(QString::fromUtf8("\u25C9"), "22",  QString::fromUtf8("Безопасно  \u2713")));
    // addRow(list, createRow(QString::fromUtf8("\u25C9"), "80",  QString::fromUtf8("Небезопасно  \u2715")));
    // addRow(list, createRow(QString::fromUtf8("\u25C9"), "443", QString::fromUtf8("Безопасно  \u2713")));

    // test_text = new QLabel("пусто");

    top->addWidget(m_serverCombo, 3);
    top->addWidget(m_modeCombo, 2);
    top->addWidget(m_customPorts, 2);
    top->addWidget(m_scanButton);
    // --- Статус ---
    m_scanStatus = new QLabel("Выберите сервер и нажмите «Сканировать»");
    m_scanStatus->setProperty("role", "hint");
    // --- Сводка ---
    m_lblOpen = new QLabel;
    m_lblCrit = new QLabel;
    m_lblHigh = new QLabel;
    m_lblVerdict = new QLabel;
    setMetric(m_lblOpen,    "Открыто портов", "—", "#E6F0F0", "#3F4948");
    setMetric(m_lblCrit,    "Критических",    "—", "#E6F0F0", "#3F4948");
    setMetric(m_lblHigh,    "Высоких",        "—", "#E6F0F0", "#3F4948");
    setMetric(m_lblVerdict, "Итоговая оценка","—", "#E6F0F0", "#3F4948");
    QHBoxLayout *summary = new QHBoxLayout;
    summary->setSpacing(8);
    summary->addWidget(m_lblOpen, 2);
    summary->addWidget(m_lblCrit, 2);
    summary->addWidget(m_lblHigh, 2);
    summary->addWidget(m_lblVerdict, 3);
    // --- Таблица результатов ---
    m_portsTable = new QTableWidget(0, 6);
    m_portsTable->setHorizontalHeaderLabels({ "Порт", "Протокол", "Состояние",
                                              "Служба / версия", "Риск", "Рекомендация" });
    m_portsTable->setShowGrid(false);
    m_portsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_portsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_portsTable->setFrameShape(QFrame::NoFrame);
    m_portsTable->verticalHeader()->setVisible(false);
    m_portsTable->setWordWrap(true);
    QHeaderView *h = m_portsTable->horizontalHeader();
    h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    h->setHighlightSections(false);
    h->setSectionResizeMode(QHeaderView::Interactive);
    m_portsTable->setColumnWidth(0, 60);
    m_portsTable->setColumnWidth(1, 75);
    m_portsTable->setColumnWidth(2, 90);
    m_portsTable->setColumnWidth(3, 170);
    m_portsTable->setColumnWidth(4, 100);
    h->setStretchLastSection(true);
    m_portsTable->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    connect(m_portsTable, &QTableWidget::cellDoubleClicked, this,
            [this](int row, int) { OnPortDoubleClicked(row); });
    // --- Низ: подсказка и экспорт ---
    QLabel *hint = new QLabel("Двойной клик по строке — открыть в базе знаний");
    hint->setProperty("role", "hint");
    QPushButton *exportButton = new QPushButton(QString::fromUtf8("↓  Экспорт CSV"));
    exportButton->setProperty("role", "primary");
    connect(exportButton, &QPushButton::clicked, this, &MainWindow::OnExportPorts);
    QHBoxLayout *bottom = new QHBoxLayout;
    bottom->addWidget(hint);
    bottom->addStretch();
    bottom->addWidget(exportButton);



    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(12);
    layout->addWidget(createHeader("Порты"));
    layout->addLayout(top);
    // layout->addWidget(test_text, 1);

    layout->addWidget(m_scanStatus);
    layout->addLayout(summary);
    layout->addWidget(m_portsTable, 1);
    layout->addLayout(bottom);
    

    // layout->addWidget(list, 1);
    return page;
}

// Список серверов из вкладки «Сервера»: текст «Имя — IP», в data лежит IP
void MainWindow::reloadServerCombo()
{
    if (!m_serverCombo) return;
    QString current = m_serverCombo->currentText();
    m_serverCombo->clear();
    try {
        for (const ServerInfo &server : DataBaseWork::instance().getServers()) {
            m_serverCombo->addItem(server.name + QString::fromUtf8(" — ") + server.ip,
                                   server.ip);
        }
    } catch (const std::runtime_error &e) {
        qDebug() << e.what();   // список серверов просто останется пустым
    }
    if (!current.isEmpty()) m_serverCombo->setEditText(current);
}
// nmap на macOS ставится через Homebrew, а приложение из Finder не видит этот путь в PATH.
// В Windows установщик nmap кладёт его в Program Files и не всегда добавляет в PATH.
QString MainWindow::findNmap()
{
    QString path = QStandardPaths::findExecutable("nmap");
    if (path.isEmpty()) {
        path = QStandardPaths::findExecutable("nmap", {
#ifdef Q_OS_WIN
                   "C:/Program Files (x86)/Nmap", "C:/Program Files/Nmap"
#else
                   "/opt/homebrew/bin", "/usr/local/bin", "/usr/bin"
#endif
               });
    }
    return path;
}
void MainWindow::setScanStatus(const QString &text)
{
    m_scanStatus->setText(text);
}
void MainWindow::OnScanServer()
{
    qDebug() << '1';
    if (m_scanProcess){
#ifdef Q_OS_WIN
        m_scanProcess->kill();        // консольный nmap на Windows не реагирует на terminate()
#else
        m_scanProcess->terminate();
#endif
        // m_scanProcess = nullptr;
        m_scanButton->setText(QString::fromUtf8("◎  Сканировать"));
        return;
    };   // скан уже идёт
    // IP: если выбран сервер из списка — берём IP из data, иначе то, что вписали
    QString target = m_serverCombo->currentText().trimmed();
    int index = m_serverCombo->currentIndex();
    if (index >= 0 && m_serverCombo->itemText(index) == m_serverCombo->currentText()) {
        target = m_serverCombo->itemData(index).toString();
    }
    static const QRegularExpression hostRx("^[A-Za-z0-9.:\\-]+$");
    if (target.isEmpty() || target.startsWith('-') || !hostRx.match(target).hasMatch()) {
        QMessageBox::warning(this, "Внимание", "Введите корректный IP-адрес или имя хоста.");
        return;
    }
    QString nmap = findNmap();
    if (nmap.isEmpty()) {
        QMessageBox::critical(this, "nmap не найден",
            "Программа nmap не установлена.\n\n"
            "macOS:  brew install nmap\n"
            "Linux:  sudo apt install nmap\n"
            "Windows:  установщик с сайта nmap.org");
        return;
    }
    // Аргументы: -sV — версии служб, -Pn — не проверять ping (многие серверы его блокируют),
    // -oX - — результат в XML прямо в stdout
    QStringList args{ "-sV", "-Pn", "-oX", "-" };
    if (m_modeCombo->currentIndex() == 3) {
        QString ports = m_customPorts->text().remove(' ');
        static const QRegularExpression portsRx("^[0-9]+(-[0-9]+)?(,[0-9]+(-[0-9]+)?)*$");
        if (!portsRx.match(ports).hasMatch()) {
            QMessageBox::warning(this, "Внимание", "Порты укажите так: 22,80,443 или 1-1024");
            return;
        }
        args << "-p" << ports;
    } else {
        args << m_modeCombo->currentData().toStringList();
    }
    args << target;
    m_scanTarget = target;
    m_portsTable->setRowCount(0);
    // m_scanButton->setEnabled(false);
    m_scanButton->setText("Сканирование… нажмите для остановки");
    setScanStatus(QString("Сканирование %1 (%2)… Это может занять до нескольких минут.")
                      .arg(target, m_modeCombo->currentText()));
    m_scanProcess = new QProcess(this);
    connect(m_scanProcess, &QProcess::finished, this, &MainWindow::OnScanFinished);
    connect(m_scanProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            setScanStatus("Не удалось запустить nmap");
            m_scanButton->setEnabled(true);
            m_scanButton->setText(QString::fromUtf8("◎  Сканировать"));
            m_scanProcess->deleteLater();
            m_scanProcess = nullptr;
        }
    });
    m_scanProcess->start(nmap, args);
}
void MainWindow::OnScanFinished()
{
    QByteArray xml = m_scanProcess->readAllStandardOutput();
    QString errors = QString::fromUtf8(m_scanProcess->readAllStandardError()).trimmed();
    m_scanProcess->deleteLater();
    m_scanProcess = nullptr;
    m_scanButton->setEnabled(true);
    m_scanButton->setText(QString::fromUtf8("◎  Сканировать"));
    if (xml.isEmpty()) {
        setScanStatus("Ошибка сканирования");
        QMessageBox::warning(this, "Ошибка nmap", errors.isEmpty() ? "nmap ничего не вернул" : errors);
        return;
    }
    parseNmapXml(xml);
}
// Разбор XML от nmap:
// <nmaprun version="7.95"> <host> <status state="up"/>
//   <ports> <port protocol="tcp" portid="22"> <state state="open"/>
//           <service name="ssh" product="OpenSSH" version="9.6p1"/> </port> </ports>
// </host> <runstats> <finished elapsed="14.20"/> </runstats> </nmaprun>
void MainWindow::parseNmapXml(const QByteArray &xml)
{
    QXmlStreamReader reader(xml);
    QString nmapVersion, elapsed;
    bool hostUp = false;
    int openCount = 0, critCount = 0, highCount = 0;
    // текущий порт, пока читаем его вложенные теги
    QString protocol, portId, state, service;
    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.isStartElement()) {
            const auto name = reader.name();
            const auto attrs = reader.attributes();
            if (name == u"nmaprun") {
                nmapVersion = attrs.value("version").toString();
            } else if (name == u"status") {
                if (attrs.value("state") == u"up") hostUp = true;
            } else if (name == u"port") {
                protocol = attrs.value("protocol").toString();
                portId = attrs.value("portid").toString();
                state.clear();
                service.clear();
            } else if (name == u"state") {
                state = attrs.value("state").toString();
            } else if (name == u"service") {
                service = attrs.value("name").toString();
                QString product = (attrs.value("product").toString() + " "
                                   + attrs.value("version").toString()).trimmed();
                if (!product.isEmpty()) service += " (" + product + ")";
            } else if (name == u"finished") {
                elapsed = attrs.value("elapsed").toString();
            }
        }
        else if (reader.isEndElement() && reader.name() == u"port") {
            if (!state.startsWith("open")) continue;   // closed/filtered не показываем
            PortRisk info = DataBaseWork::instance().findPortRisk(portId.toInt(), protocol);
            QString risk = info.found ? info.risk : "Нет в базе";
            QString recommendation = info.found ? info.recommendation
                                                : "Проверить, что это за служба и нужна ли она";
            ++openCount;
            if (risk == "Критический") ++critCount;
            if (risk == "Высокий") ++highCount;
            int row = m_portsTable->rowCount();
            m_portsTable->insertRow(row);
            const QStringList cells{ portId, protocol, state, service, risk, recommendation };
            for (int col = 0; col < cells.size(); ++col) {
                auto *item = new QTableWidgetItem(cells[col]);
                QColor bg = riskBackground(risk);
                if (bg.isValid()) item->setBackground(bg);
                if (col == 4) item->setForeground(riskForeground(risk));
                if (col == 5) item->setToolTip(recommendation);
                m_portsTable->setItem(row, col, item);
            }
        }
    }
    if (reader.hasError()) {
        setScanStatus("Не удалось разобрать ответ nmap: " + reader.errorString());
        return;
    }
    // --- Сводка ---
    setMetric(m_lblOpen, "Открыто портов", QString::number(openCount), "#E6F0F0", "#161D1D");
    setMetric(m_lblCrit, "Критических", QString::number(critCount),
              critCount ? "#FCEBEB" : "#E6F0F0", critCount ? "#A32D2D" : "#161D1D");
    setMetric(m_lblHigh, "Высоких", QString::number(highCount),
              highCount ? "#FAEEDA" : "#E6F0F0", highCount ? "#854F0B" : "#161D1D");
    if (!hostUp)            setMetric(m_lblVerdict, "Итоговая оценка", "Хост недоступен", "#E6F0F0", "#3F4948");
    else if (critCount > 0) setMetric(m_lblVerdict, "Итоговая оценка", "Опасно",          "#FCEBEB", "#A32D2D");
    else if (highCount > 0) setMetric(m_lblVerdict, "Итоговая оценка", "Есть риски",      "#FAEEDA", "#854F0B");
    else                    setMetric(m_lblVerdict, "Итоговая оценка", "Безопасно",       "#EAF3DE", "#3B6D11");
    setScanStatus(QString::fromUtf8("✓ Скан %1 завершён за %2 с · nmap %3 · %4")
                      .arg(m_scanTarget, elapsed, nmapVersion,
                           QDateTime::currentDateTime().toString("dd.MM.yyyy HH:mm")));
}

// Двойной клик: переходим в «Базу знаний» и ищем этот порт
void MainWindow::OnPortDoubleClicked(int row)
{
    QTableWidgetItem *item = m_portsTable->item(row, 0);
    if (!item) return;
    m_pages->setCurrentIndex(2);
    if (m_navGroup && m_navGroup->button(2)) m_navGroup->button(2)->setChecked(true);
    m_knowledge_search->setText(item->text());
}
// Экспорт таблицы в CSV (разделитель «;», открывается в Excel)
void MainWindow::OnExportPorts()
{
    if (m_portsTable->rowCount() == 0) {
        QMessageBox::information(this, "Инфо", "Сначала выполните сканирование.");
        return;
    }
    QString fileName = QFileDialog::getSaveFileName(this, "Сохранить отчёт",
                           QString("scan_%1.csv").arg(m_scanTarget), "CSV (*.csv)");
    if (fileName.isEmpty()) return;
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Ошибка", "Не удалось сохранить файл.");
        return;
    }
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out.setGenerateByteOrderMark(true);   // чтобы Excel понял кириллицу
    auto csvField = [](QString s) {
        s.replace('"', "\"\"");
        return QChar('"') + s + QChar('"');
    };
    QStringList header;
    for (int col = 0; col < m_portsTable->columnCount(); ++col)
        header << csvField(m_portsTable->horizontalHeaderItem(col)->text());
    out << header.join(';') << "\n";
    for (int row = 0; row < m_portsTable->rowCount(); ++row) {
        QStringList line;
        for (int col = 0; col < m_portsTable->columnCount(); ++col)
            line << csvField(m_portsTable->item(row, col) ? m_portsTable->item(row, col)->text() : "");
        out << line.join(';') << "\n";
    }
    setScanStatus("Отчёт сохранён: " + fileName);
}

// void MainWindow::OnScanServer(){
//     QString ip = ipScanEdit->text().trimmed();

//     auto *process = new QProcess(this);
    
//     test_text -> setText(ip);
    // connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), 
    //     this, [this, process, ind](int exitCode, QProcess::ExitStatus exitStatus) {
    //         // qDebug() <<"=====================111";
    //     if (exitStatus == QProcess::NormalExit) {
    //         // Read the standard output 
    //         QString output = QString(process->readAllStandardOutput()); 
    //         // Read the error output 
    //         qDebug() << output;

    //         if(output.contains("time=")){

    //             m_servers_model->setData(m_servers_model->index(ind.row(), 3), output.section("time=", 1, 1).section(" ", 0, 0));

    //         }
    //         else{
    //             m_servers_model->setData(m_servers_model->index(ind.row(), 3), "нет доступа");
    //         }
            
    //     } });
    // process->start("ping", QStringList() << "-c" <<  "1" << "-W" << "2000" << ip);


// }

// ===== Экран «База знаний» =====

//сделать функцию как страница серверы (83) без кнопок и ввода
// Первое число из поля «Порт»: "5900–5903" -> 5900, "1812/1813" -> 1812
static int firstNumber(const QString &text)
{
    QRegularExpressionMatch m = QRegularExpression("\\d+").match(text);
    return m.hasMatch() ? m.captured(0).toInt() : 0;
}

// Уровень риска числом, чтобы сортировать от опасного к безопасному
static int riskLevel(const QString &risk)
{
    if (risk == "Критический") return 4;
    if (risk == "Высокий")     return 3;
    if (risk == "Средний")     return 2;
    if (risk == "Низкий")      return 1;
    return 0;
}

QWidget *MainWindow::createKnowledgePage()
{
    QWidget *page = new QWidget;

    // Пустая модель с заголовками; заполняется в fillKnowledgeTable()
    m_knowledge_model = new QStandardItemModel(this);
    m_knowledge_model->setHorizontalHeaderLabels(
        { "Порт", "Протокол", "Служба", "Риск", "Описание", "Рекомендации" });

    m_knowledge_proxy = new QSortFilterProxyModel(this);
    m_knowledge_proxy->setSourceModel(m_knowledge_model);
    m_knowledge_proxy->setFilterKeyColumn(-1);                        // искать во всех колонках
    m_knowledge_proxy->setFilterCaseSensitivity(Qt::CaseInsensitive); //

    m_knowledge_search = new QLineEdit;
    m_knowledge_search->setPlaceholderText(QString::fromUtf8("\U0001F50D  Поиск: порт, служба, риск..."));
    m_knowledge_search->setClearButtonEnabled(true);

    m_knowledge_count = new QLabel;
    m_knowledge_count->setProperty("role", "hint");

    // Фильтруем при каждом изменении текста
    connect(m_knowledge_search, &QLineEdit::textChanged, this,
            [this](const QString &text) {
                m_knowledge_proxy->setFilterFixedString(text.trimmed());
                updateKnowledgeCount();
            });

    // Сортировка
    m_knowledge_sort = new QComboBox;
    m_knowledge_sort->addItems({ "Как в базе", "По порту", "По риску", "По службе" });

    // Фильтр по риску
    m_knowledge_risk = new QComboBox;
    m_knowledge_risk->addItems({ "Все риски", "Критический", "Высокий", "Средний", "Низкий" });

    connect(m_knowledge_sort, &QComboBox::currentIndexChanged, this, &MainWindow::fillKnowledgeTable);
    connect(m_knowledge_risk, &QComboBox::currentIndexChanged, this, &MainWindow::fillKnowledgeTable);

    QHBoxLayout *searchRow = new QHBoxLayout;
    searchRow->setSpacing(10);
    searchRow->addWidget(m_knowledge_search, 1);
    searchRow->addWidget(new QLabel("Сортировка:"));
    searchRow->addWidget(m_knowledge_sort);
    searchRow->addWidget(new QLabel("Риск:"));
    searchRow->addWidget(m_knowledge_risk);
    searchRow->addWidget(m_knowledge_count);

    // Таблица (одна!)
    m_knowledge_view = new QTableView;
    m_knowledge_view->setModel(m_knowledge_proxy);
    setupTableView(m_knowledge_view);
    m_knowledge_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_knowledge_view->setWordWrap(true);
    m_knowledge_view->setTextElideMode(Qt::ElideNone);

 
    QHeaderView *h = m_knowledge_view->horizontalHeader();
    h->setSectionResizeMode(QHeaderView::Interactive);
    m_knowledge_view->setColumnWidth(0, 90);    // Порт
    m_knowledge_view->setColumnWidth(1, 80);    // Протокол
    m_knowledge_view->setColumnWidth(2, 140);   // Служба
    m_knowledge_view->setColumnWidth(3, 90);    // Риск
    h->setSectionResizeMode(4, QHeaderView::Stretch);  // Описание
    h->setSectionResizeMode(5, QHeaderView::Stretch);  // Рекомендации
    m_knowledge_view->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    //

    // Раскладка экрана
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(12);
    layout->addWidget(createHeader("База знаний"));
    layout->addLayout(searchRow);              // поиск — ЭТОГО ТОЖЕ НЕ БЫЛО
    layout->addWidget(m_knowledge_view, 1);

    fillKnowledgeTable();   // первое заполнение таблицы
    return page;
}

// Заполнение таблицы базы знаний.
// Данные берутся в контейнер std::vector, потом фильтруются и сортируются
// стандартными алгоритмами (std::remove_if, std::stable_sort).
void MainWindow::fillKnowledgeTable()
{
    std::vector<KnowledgeRow> rows = DataBaseWork::instance().getKnowledge();
    m_knowledge_total = (int)rows.size();

    // ----- Фильтр по риску -----
    if (m_knowledge_risk->currentIndex() > 0) {          // 0 = «Все риски»
        QString wanted = m_knowledge_risk->currentText();
        rows.erase(std::remove_if(rows.begin(), rows.end(),
                                  [&wanted](const KnowledgeRow &r) { return r.risk != wanted; }),
                   rows.end());
    }

    // ----- Сортировка -----
    // stable_sort: при равенстве записи остаются в исходном порядке
    switch (m_knowledge_sort->currentIndex()) {
    case 1:   // по порту (по возрастанию)
        std::stable_sort(rows.begin(), rows.end(),
                         [](const KnowledgeRow &a, const KnowledgeRow &b) {
                             return firstNumber(a.port) < firstNumber(b.port);
                         });
        break;
    case 2:   // по риску (сначала самые опасные)
        std::stable_sort(rows.begin(), rows.end(),
                         [](const KnowledgeRow &a, const KnowledgeRow &b) {
                             return riskLevel(a.risk) > riskLevel(b.risk);
                         });
        break;
    case 3:   // по службе (по алфавиту)
        std::stable_sort(rows.begin(), rows.end(),
                         [](const KnowledgeRow &a, const KnowledgeRow &b) {
                             return a.service.compare(b.service, Qt::CaseInsensitive) < 0;
                         });
        break;
    default:  // как в базе — ничего не делаем
        break;
    }

    // ----- Вывод в таблицу -----
    m_knowledge_model->removeRows(0, m_knowledge_model->rowCount());
    for (const KnowledgeRow &r : rows) {
        QList<QStandardItem *> items;
        items << new QStandardItem(r.port)
              << new QStandardItem(r.protocol)
              << new QStandardItem(r.service)
              << new QStandardItem(r.risk)
              << new QStandardItem(r.description)
              << new QStandardItem(r.recommendation);
        m_knowledge_model->appendRow(items);
    }

    updateKnowledgeCount();
}

void MainWindow::updateKnowledgeCount()
{
    m_knowledge_count->setText(QString("Найдено: %1 из %2")
                                   .arg(m_knowledge_proxy->rowCount())
                                   .arg(m_knowledge_total));
}


void MainWindow::setupTableView(QTableView *view)
{
    view->setShowGrid(false);
    view->setAlternatingRowColors(true);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setFrameShape(QFrame::NoFrame);
    view->verticalHeader()->setVisible(false);
    view->horizontalHeader()->setStretchLastSection(true);
    view->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    view->horizontalHeader()->setHighlightSections(false);
}

// Заголовок экрана: «≡  Название»
QWidget *MainWindow::createHeader(const QString &title)
{
    QLabel *label = new QLabel(QString::fromUtf8("\u2261  ") + title);
    label->setProperty("role", "title");
    return label;
}

// Строка списка: значок слева, текст, текст справа
QWidget *MainWindow::createRow(const QString &icon, const QString &text,
                               const QString &rightText)
{
    QWidget *row = new QWidget;
    QLabel *iconLabel = new QLabel(icon);
    iconLabel->setFixedWidth(20);
    QLabel *textLabel = new QLabel(text);
    QLabel *rightLabel = new QLabel(rightText);
    rightLabel->setProperty("role", "hint");

    QHBoxLayout *layout = new QHBoxLayout(row);
    layout->setContentsMargins(6, 10, 6, 10);
    layout->addWidget(iconLabel);
    layout->addWidget(textLabel);
    layout->addStretch();
    layout->addWidget(rightLabel);
    return row;
}

void MainWindow::addRow(QListWidget *list, QWidget *row)
{
    QListWidgetItem *item = new QListWidgetItem(list);
    item->setSizeHint(row->sizeHint());
    list->setItemWidget(item, row);
}