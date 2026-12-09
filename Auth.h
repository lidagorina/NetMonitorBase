#ifndef AUTH_H
#define AUTH_H

#include <QString>

// Одна запись в бинарном файле users.dat.
// Размер у всех записей одинаковый (32 + 65 байт),
// поэтому файл можно читать по одной записи.
struct UserRecord {
    char login[32];   // логин пользователя
    char hash[65];    // SHA-256 от пароля: 64 символа + '\0'
};

// Работа с пользователями: создание единственного пользователя
// (при первом запуске), вход и смена пароля.
// Пароль в файле не хранится — только его хэш.
class Auth
{
public:
    // Хэш-функция: пароль -> строка из 64 шестнадцатеричных символов
    static QString hashPassword(const QString &password);

    // Создан ли уже пользователь (в users.dat есть хотя бы одна запись).
    // По этому решаем, что показать при запуске: создание или вход.
    static bool hasAnyUser();

    // Создание пользователя при первом запуске.
    // Если пользователь уже есть — второго создать нельзя.
    // (может выбросить std::invalid_argument или FileException)
    static void createUser(const QString &login, const QString &password);

    // Вход: true, если логин найден и хэш пароля совпал
    // (может выбросить FileException)
    static bool checkUser(const QString &login, const QString &password);

    // Смена пароля: проверяет текущий пароль и перезаписывает хэш
    // прямо в записи пользователя в users.dat
    // (может выбросить std::invalid_argument или FileException)
    static void changePassword(const QString &login,
                               const QString &oldPassword,
                               const QString &newPassword);

    // Удаление пользователя: проверяет пароль и очищает users.dat.
    // После этого при запуске снова предлагается создать пользователя.
    // (может выбросить std::invalid_argument или FileException)
    static void deleteUser(const QString &login, const QString &password);

private:
    static QString usersFilePath();   // путь к users.dat рядом с программой
};

#endif // AUTH_H
