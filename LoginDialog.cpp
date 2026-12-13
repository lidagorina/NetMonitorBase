#include "LoginDialog.h"
#include "Auth.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include <stdexcept>

LoginDialog::LoginDialog(QWidget *parent)
    : QDialog(parent)
{
    // Есть ли уже пользователь — от этого зависит режим окна
    try {
        m_firstRun = !Auth::hasAnyUser();
    } catch (const std::runtime_error &e) {
        QMessageBox::critical(this, "Ошибка базы данных", QString::fromStdString(e.what()));
    }

    setWindowTitle(m_firstRun ? "NetMonitor — первый запуск" : "NetMonitor — вход");
    setMinimumWidth(320);

    QLabel *title = new QLabel(m_firstRun
                                   ? QString::fromUtf8("≡  Создание пользователя")
                                   : QString::fromUtf8("≡  Вход в систему"));
    title->setProperty("role", "title");

    m_loginEdit = new QLineEdit;
    m_loginEdit->setPlaceholderText("Логин");

    m_passwordEdit = new QLineEdit;
    m_passwordEdit->setPlaceholderText(m_firstRun ? "Пароль (не короче 4 символов)" : "Пароль");
    m_passwordEdit->setEchoMode(QLineEdit::Password);   // точки вместо символов

    QPushButton *okButton = new QPushButton(m_firstRun ? "Создать и войти" : "Войти");
    okButton->setProperty("role", "primary");
    okButton->setDefault(true);                         // срабатывает по Enter

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(12);
    layout->addWidget(title);

    if (m_firstRun) {
        QLabel *hint = new QLabel("Программа запущена впервые.\n"
                                  "Придумайте логин и пароль для входа.");
        hint->setProperty("role", "hint");
        layout->addWidget(hint);

        m_repeatEdit = new QLineEdit;
        m_repeatEdit->setPlaceholderText("Повторите пароль");
        m_repeatEdit->setEchoMode(QLineEdit::Password);

        connect(okButton, &QPushButton::clicked, this, &LoginDialog::onCreateUser);
    } else {
        connect(okButton, &QPushButton::clicked, this, &LoginDialog::onLogin);
    }

    layout->addWidget(m_loginEdit);
    layout->addWidget(m_passwordEdit);
    if (m_repeatEdit) {
        layout->addWidget(m_repeatEdit);
    }

    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(okButton);
    layout->addLayout(buttons);
}

QString LoginDialog::login() const
{
    return m_loginEdit->text().trimmed();
}

void LoginDialog::onLogin()
{
    try {
        if (Auth::checkUser(m_loginEdit->text(), m_passwordEdit->text())) {
            accept();   // закрываем окно с результатом «успех»
        } else {
            QMessageBox::warning(this, "Ошибка", "Неверный логин или пароль.");
            m_passwordEdit->clear();
        }
    } catch (const std::runtime_error &e) {
        QMessageBox::critical(this, "Ошибка базы данных", QString::fromStdString(e.what()));
    }
}

void LoginDialog::onCreateUser()
{
    if (m_passwordEdit->text() != m_repeatEdit->text()) {
        QMessageBox::warning(this, "Ошибка ввода", "Пароли не совпадают.");
        m_repeatEdit->clear();
        m_repeatEdit->setFocus();
        return;
    }

    try {
        Auth::createUser(m_loginEdit->text(), m_passwordEdit->text());
        QMessageBox::information(this, "Готово",
                                 "Пользователь создан. При следующих запусках "
                                 "входите с этим логином и паролем.");
        accept();   // сразу пускаем в программу
    } catch (const std::invalid_argument &e) {
        // ошибка во введённых данных (пустой логин, короткий пароль...)
        QMessageBox::warning(this, "Ошибка ввода", QString::fromStdString(e.what()));
    } catch (const std::runtime_error &e) {
        // ошибка при работе с базой данных
        QMessageBox::critical(this, "Ошибка базы данных", QString::fromStdString(e.what()));
    }
}
