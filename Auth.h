#ifndef AUTH_H
#define AUTH_H

#include <QString>

// Работа с пользователем: создание единственного пользователя
// (при первом запуске), вход, смена пароля и удаление.
// Пароль в базе не хранится — только его хэш (таблица users в PostgreSQL).
class Auth
{
public:
    // Хэш-функция: пароль -> строка из 64 шестнадцатеричных символов
    static QString hashPassword(const QString &password);

    // Создан ли уже пользователь.
    // По этому решаем, что показать при запуске: создание или вход.
    // (может выбросить DbException)
    static bool hasAnyUser();

    // Создание пользователя при первом запуске.
    // Если пользователь уже есть — второго создать нельзя.
    // (может выбросить std::invalid_argument или DbException)
    static void createUser(const QString &login, const QString &password);

    // Вход: true, если логин найден и хэш пароля совпал
    // (может выбросить DbException)
    static bool checkUser(const QString &login, const QString &password);

    // Смена пароля: проверяет текущий пароль и записывает новый хэш
    // (может выбросить std::invalid_argument или DbException)
    static void changePassword(const QString &login,
                               const QString &oldPassword,
                               const QString &newPassword);

    // Удаление пользователя: проверяет пароль и удаляет запись.
    // После этого при запуске снова предлагается создать пользователя.
    // (может выбросить std::invalid_argument или DbException)
    static void deleteUser(const QString &login, const QString &password);
};

#endif // AUTH_H
