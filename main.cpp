#include <QApplication>
#include "mainwindow.h"
#include"DataBase.h"
#include<QStyleHints>
#include<QMessageBox>
#include<stdexcept>

#include "LoginDialog.h"
#include "FileException.h"

// Оформление как на макете: светлый фон, фиолетовые кнопки
static const char *STYLE = R"(
QWidget { font-size: 13px; color: #1D1B20; }
QMainWindow { background: #FEF7FF; }
QDialog { background: #FEF7FF; }

QFrame#card {
    background: #FEF7FF;
    border: 1px solid #79747E;
    border-radius: 16px;
}
QLabel[role="title"] { font-size: 18px; }
QLabel[role="hint"]  { color: #49454F; font-size: 12px; }

/* Кнопки бокового меню */
QPushButton[role="nav"] {
    background: transparent;
    border: 1px solid #CAC4D0;
    border-radius: 16px;
    padding: 7px 14px;
    text-align: left;
    margin: 5px;
}
QPushButton[role="nav"]:hover   { background: #F3EDF7; }
QPushButton[role="nav"]:checked { background: #E8DEF8; border-color: #E8DEF8; }

/* Фиолетовые кнопки */
QPushButton[role="primary"] {
    background: #6750A4;
    color: white;
    border: none;
    border-radius: 18px;
    padding: 9px 20px;
    font-weight: 600;
}
QPushButton[role="primary"]:hover   { background: #7965AF; }
QPushButton[role="primary"]:pressed { background: #4F378B; }

/* Поля ввода */
QLineEdit {
    background: #E6E0E9;
    border: none;
    border-bottom: 1px solid #49454F;
    border-top-left-radius: 4px;
    border-top-right-radius: 4px;
    padding: 10px;
}
QLineEdit:focus { border-bottom: 2px solid #6750A4; }

/* Списки */
QListWidget { background: transparent; border: none; outline: none; }
QListWidget::item { border-bottom: 1px solid #CAC4D0; }
QListWidget::item:selected { background: #F3EDF7; color: #1D1B20; }
QListWidget#knowledgeList { background: #F7F2FA; border-radius: 8px; }
QListWidget#knowledgeList::item { padding: 8px; }

QTableView {
    background: #FEF7FF;                 /* тот же цвет, что у карточки */
    alternate-background-color: #F7F2FA; /* лёгкая "зебра" */
    color: #1D1B20;
    border: none;
    gridline-color: #E7E0EC;
    selection-background-color: #E8DEF8;
    selection-color: #1D1B20;
    outline: none;
}


QHeaderView { background: #FEF7FF; border: none; }
QHeaderView::section {
    background: #FEF7FF;
    color: #49454F;
    border: none;
    border-bottom: 2px solid #CAC4D0;
    padding: 8px 6px;
    font-weight: 600;
}
QTableCornerButton::section { background: #FEF7FF; border: none; }
 
/* Полосы прокрутки, чтобы тоже не были чёрными */
QScrollBar:vertical, QScrollBar:horizontal { background: transparent; border: none; }
QScrollBar:vertical   { width: 10px; }
QScrollBar:horizontal { height: 10px; }
QScrollBar::handle { background: #CAC4D0; border-radius: 5px; min-height: 24px; min-width: 24px; }
QScrollBar::handle:hover { background: #79747E; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }
 
/* Кнопка «Удалить» — красная, чтобы отличалась от «Добавить» */
QPushButton[role="danger"] {
    background: #B3261E;
    color: white;
    border: none;
    border-radius: 18px;
    padding: 9px 20px;
    font-weight: 600;
}
QPushButton[role="danger"]:hover   { background: #C4433B; }
QPushButton[role="danger"]:pressed { background: #8C1D18; }
)";

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setStyle("Fusion");   // одинаковый вид на всех ОС, не зависит от тёмной темы macOS
    app.styleHints()->setColorScheme(Qt::ColorScheme::Light);
    app.setStyleSheet(QString::fromUtf8(STYLE));


    // 1. Подключаемся к PostgreSQL (при первом запуске база знаний заполняется из CSV)
    try {
        DataBaseWork::instance().init();
    } catch (const FileException &e) {
        // нет CSV — база знаний будет пустой, но программа работает
        QMessageBox::warning(nullptr, "Внимание", QString::fromStdString(e.what()));
    } catch (const std::exception &e) {
        // нет подключения к базе — дальше работать нельзя
        QMessageBox::critical(nullptr, "Ошибка", QString::fromStdString(e.what()));
        return 1;
    }

    // 2. Окно входа. Если пользователь закрыл его — выходим из программы
    LoginDialog login;
    if (login.exec() != QDialog::Accepted) {
        return 0;
    }

    // 3. Главное окно
    MainWindow window(login.login());
    window.show();
    return app.exec();
}