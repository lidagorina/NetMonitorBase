#include "Auth.h"
#include "DataBase.h"

#include <QCryptographicHash>
#include <QSqlQuery>
#include <QVariant>

#include <stdexcept>

// Хэш-функция SHA-256.
// Один и тот же пароль всегда даёт один и тот же хэш,
// но по хэшу нельзя узнать сам пароль.
QString Auth::hashPassword(const QString &password)
{
    QByteArray hash = QCryptographicHash::hash(password.toUtf8(),
                                               QCryptographicHash::Sha256);
    return QString::fromLatin1(hash.toHex());   // 64 символа
}

bool Auth::hasAnyUser()
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM users");
    DataBaseWork::exec(query);
    query.next();
    return query.value(0).toInt() > 0;
}

void Auth::createUser(const QString &login, const QString &password)
{
    // Пользователь может быть только один
    if (hasAnyUser()) {
        throw std::invalid_argument("Пользователь уже создан. Используйте вход");
    }

    // Проверка введённых данных
    QString cleanLogin = login.trimmed();
    if (cleanLogin.isEmpty()) {
        throw std::invalid_argument("Логин не может быть пустым");
    }
    if (cleanLogin.size() > 31) {
        throw std::invalid_argument("Логин слишком длинный");
    }
    if (password.length() < 4) {
        throw std::invalid_argument("Пароль должен быть не короче 4 символов");
    }

    QSqlQuery query;
    query.prepare("INSERT INTO users (login, hash) VALUES (:login, :hash)");
    query.bindValue(":login", cleanLogin);
    query.bindValue(":hash", hashPassword(password));
    DataBaseWork::exec(query);
}

bool Auth::checkUser(const QString &login, const QString &password)
{
    // Берём хэш из базы и сравниваем с хэшем введённого пароля
    QSqlQuery query;
    query.prepare("SELECT hash FROM users WHERE login = :login");
    query.bindValue(":login", login.trimmed());
    DataBaseWork::exec(query);

    if (!query.next()) {
        return false;   // логин не найден
    }
    return query.value(0).toString() == hashPassword(password);
}

void Auth::changePassword(const QString &login,
                          const QString &oldPassword,
                          const QString &newPassword)
{
    // Проверка нового пароля (те же правила, что при создании)
    if (newPassword.length() < 4) {
        throw std::invalid_argument("Новый пароль должен быть не короче 4 символов");
    }
    if (newPassword == oldPassword) {
        throw std::invalid_argument("Новый пароль совпадает с текущим");
    }
    if (!checkUser(login, oldPassword)) {
        throw std::invalid_argument("Текущий пароль введён неверно");
    }

    QSqlQuery query;
    query.prepare("UPDATE users SET hash = :hash WHERE login = :login");
    query.bindValue(":hash", hashPassword(newPassword));
    query.bindValue(":login", login.trimmed());
    DataBaseWork::exec(query);
}

void Auth::deleteUser(const QString &login, const QString &password)
{
    // Удалить может только сам пользователь, знающий пароль
    if (!checkUser(login, password)) {
        throw std::invalid_argument("Неверный пароль");
    }

    QSqlQuery query;
    query.prepare("DELETE FROM users WHERE login = :login");
    query.bindValue(":login", login.trimmed());
    DataBaseWork::exec(query);
}
