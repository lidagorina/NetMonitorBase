#ifndef LOGINDIALOG_H
#define LOGINDIALOG_H

#include <QDialog>

class QLineEdit;

// Окно при запуске программы. Работает в одном из двух режимов:
//  - первый запуск (пользователя ещё нет) — создание пользователя;
//  - последующие запуски — только вход.
// Если вход (или создание) успешный — открывается главное окно.
class LoginDialog : public QDialog
{
public:
    explicit LoginDialog(QWidget *parent = nullptr);

    // Логин, под которым выполнен вход (нужен главному окну)
    QString login() const;

private:
    void onLogin();        // кнопка «Войти»
    void onCreateUser();   // кнопка «Создать пользователя» (первый запуск)

    bool m_firstRun = false;                 // true — режим создания пользователя
    QLineEdit *m_loginEdit = nullptr;
    QLineEdit *m_passwordEdit = nullptr;
    QLineEdit *m_repeatEdit = nullptr;       // повтор пароля (только при создании)
};

#endif // LOGINDIALOG_H
