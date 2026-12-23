#include <QApplication>
#include "mainwindow.h"
#include"DataBase.h"
#include<QStyleHints>
#include<QMessageBox>
#include<stdexcept>

#include "LoginDialog.h"
#include "FileException.h"

// Оформление: светлый фон, бирюзовые кнопки
static const char *STYLE = R"(
QWidget { font-size: 13px; color: #161D1D; }
QMainWindow { background: #F5FAFA; }
QDialog { background: #F5FAFA; }

QFrame#card {
    background: #F5FAFA;
    border: 1px solid #6F7979;
    border-radius: 16px;
}
QLabel[role="title"] { font-size: 18px; }
QLabel[role="hint"]  { color: #3F4948; font-size: 12px; }

/* Кнопки бокового меню */
QPushButton[role="nav"] {
    background: transparent;
    border: 1px solid #BEC9C8;
    border-radius: 16px;
    padding: 7px 14px;
    text-align: left;
    margin: 5px;
}
QPushButton[role="nav"]:hover   { background: #E6F0F0; }
QPushButton[role="nav"]:checked { background: #CCE8E7; border-color: #CCE8E7; }

/* Основные (бирюзовые) кнопки */
QPushButton[role="primary"] {
    background: #006A6A;
    color: white;
    border: none;
    border-radius: 18px;
    padding: 9px 20px;
    font-weight: 600;
}
QPushButton[role="primary"]:hover   { background: #1A7F7F; }
QPushButton[role="primary"]:pressed { background: #004F4F; }

/* Поля ввода */
QLineEdit {
    background: #DDE6E6;
    border: none;
    border-bottom: 1px solid #3F4948;
    border-top-left-radius: 4px;
    border-top-right-radius: 4px;
    padding: 10px;
}
QLineEdit:focus { border-bottom: 2px solid #006A6A; }

/* Списки */
QListWidget { background: transparent; border: none; outline: none; }
QListWidget::item { border-bottom: 1px solid #BEC9C8; }
QListWidget::item:selected { background: #E6F0F0; color: #161D1D; }
QListWidget#knowledgeList { background: #EEF5F5; border-radius: 8px; }
QListWidget#knowledgeList::item { padding: 8px; }

QTableView {
    background: #F5FAFA;                 /* тот же цвет, что у карточки */
    alternate-background-color: #EEF5F5; /* лёгкая "зебра" */
    color: #161D1D;
    border: none;
    gridline-color: #DCE5E4;
    selection-background-color: #CCE8E7;
    selection-color: #161D1D;
    outline: none;
}


QHeaderView { background: #F5FAFA; border: none; }
QHeaderView::section {
    background: #F5FAFA;
    color: #3F4948;
    border: none;
    border-bottom: 2px solid #BEC9C8;
    padding: 8px 6px;
    font-weight: 600;
}
QTableCornerButton::section { background: #F5FAFA; border: none; }
 
/* Полосы прокрутки, чтобы тоже не были чёрными */
QScrollBar:vertical, QScrollBar:horizontal { background: transparent; border: none; }
QScrollBar:vertical   { width: 10px; }
QScrollBar:horizontal { height: 10px; }
QScrollBar::handle { background: #BEC9C8; border-radius: 5px; min-height: 24px; min-width: 24px; }
QScrollBar::handle:hover { background: #6F7979; }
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