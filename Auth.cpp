#include "Auth.h"
#include "FileException.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFileInfo>

#include <fstream>
#include <cstring>
#include <stdexcept>

// users.dat лежит в той же папке, что и программа
QString Auth::usersFilePath()
{
    return QCoreApplication::applicationDirPath() + "/users.dat";
}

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
    QFileInfo info(usersFilePath());
    // Файла нет или в нём нет ни одной полной записи — пользователя нет
    return info.exists() && info.size() >= (qint64)sizeof(UserRecord);
}

void Auth::createUser(const QString &login, const QString &password)
{
    // Пользователь может быть только один
    if (hasAnyUser()) {
        throw std::invalid_argument("Пользователь уже создан. Используйте вход");
    }

    // Проверка введённых данных
    QByteArray loginBytes = login.trimmed().toUtf8();
    if (loginBytes.isEmpty()) {
        throw std::invalid_argument("Логин не может быть пустым");
    }
    if (loginBytes.size() >= (int)sizeof(UserRecord::login)) {
        throw std::invalid_argument("Логин слишком длинный");
    }
    if (password.length() < 4) {
        throw std::invalid_argument("Пароль должен быть не короче 4 символов");
    }
    // Заполняем запись
    UserRecord rec;
    std::memset(&rec, 0, sizeof(UserRecord));   // обнуляем, чтобы не было мусора
    std::strncpy(rec.login, loginBytes.constData(), sizeof(rec.login) - 1);
    QByteArray hashBytes = hashPassword(password).toLatin1();
    std::strncpy(rec.hash, hashBytes.constData(), sizeof(rec.hash) - 1);

    // Создаём файл заново (trunc), в нём будет одна запись
    std::ofstream file(usersFilePath().toStdString(),
                       std::ios::binary | std::ios::trunc);
    if (!file.is_open()) {
        throw FileException("Не удалось открыть файл пользователей для записи");
    }
    file.write(reinterpret_cast<const char *>(&rec), sizeof(UserRecord));
    if (!file) {
        throw FileException("Ошибка записи в файл пользователей");
    }
}

bool Auth::checkUser(const QString &login, const QString &password)
{
    if (!QFileInfo::exists(usersFilePath())) {
        return false;   // никто ещё не зарегистрирован
    }

    std::ifstream file(usersFilePath().toStdString(), std::ios::binary);
    if (!file.is_open()) {
        throw FileException("Не удалось открыть файл пользователей для чтения");
    }

    // Считаем хэш введённого пароля и сравниваем с хэшем из файла
    QByteArray loginBytes = login.trimmed().toUtf8();
    QByteArray hashBytes = hashPassword(password).toLatin1();

    UserRecord rec;
    while (file.read(reinterpret_cast<char *>(&rec), sizeof(UserRecord))) {
        if (std::strcmp(rec.login, loginBytes.constData()) == 0) {
            return std::strcmp(rec.hash, hashBytes.constData()) == 0;
        }
    }
    return false;   // логин не найден
}

void Auth::changePassword(const QString &login,
                          const QString &oldPassword,
                          const QString &newPassword)
{
    // Проверка нового пароля (те же правила, что при регистрации)
    if (newPassword.length() < 4) {
        throw std::invalid_argument("Новый пароль должен быть не короче 4 символов");
    }
    if (newPassword == oldPassword) {
        throw std::invalid_argument("Новый пароль совпадает с текущим");
    }

    if (!QFileInfo::exists(usersFilePath())) {
        throw FileException("Файл пользователей не найден");
    }

    // Открываем файл сразу на чтение и запись, чтобы изменить запись на месте
    std::fstream file(usersFilePath().toStdString(),
                      std::ios::binary | std::ios::in | std::ios::out);
    if (!file.is_open()) {
        throw FileException("Не удалось открыть файл пользователей");
    }

    QByteArray loginBytes = login.trimmed().toUtf8();
    QByteArray oldHash = hashPassword(oldPassword).toLatin1();

    // Все записи одного размера, поэтому позиция записи = номер * sizeof(UserRecord)
    UserRecord rec;
    std::streamoff pos = 0;
    while (file.read(reinterpret_cast<char *>(&rec), sizeof(UserRecord))) {
        if (std::strcmp(rec.login, loginBytes.constData()) == 0) {
            if (std::strcmp(rec.hash, oldHash.constData()) != 0) {
                throw std::invalid_argument("Текущий пароль введён неверно");
            }

            // Записываем новый хэш в ту же запись
            QByteArray newHash = hashPassword(newPassword).toLatin1();
            std::memset(rec.hash, 0, sizeof(rec.hash));
            std::strncpy(rec.hash, newHash.constData(), sizeof(rec.hash) - 1);

            file.seekp(pos);   // возвращаемся к началу найденной записи
            file.write(reinterpret_cast<const char *>(&rec), sizeof(UserRecord));
            if (!file) {
                throw FileException("Ошибка записи в файл пользователей");
            }
            return;
        }
        pos += sizeof(UserRecord);
    }

    throw std::invalid_argument("Пользователь не найден");
}

void Auth::deleteUser(const QString &login, const QString &password)
{
    // Удалить может только сам пользователь, знающий пароль
    if (!checkUser(login, password)) {
        throw std::invalid_argument("Неверный пароль");
    }

    // Пользователь в программе один, поэтому просто очищаем файл:
    // пустой users.dat = пользователя нет (см. hasAnyUser)
    std::ofstream file(usersFilePath().toStdString(),
                       std::ios::binary | std::ios::trunc);
    if (!file.is_open()) {
        throw FileException("Не удалось открыть файл пользователей для записи");
    }
}
