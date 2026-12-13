#ifndef DBEXCEPTION_H
#define DBEXCEPTION_H

#include <stdexcept>
#include <string>

// Своё исключение для ошибок PostgreSQL
// (нет драйвера, не удалось подключиться, ошибка SQL-запроса).
// Наследуется от std::runtime_error, как и FileException.
class DbException : public std::runtime_error
{
public:
    explicit DbException(const std::string &message)
        : std::runtime_error(message) {}
};

#endif // DBEXCEPTION_H
