#ifndef FILEEXCEPTION_H
#define FILEEXCEPTION_H

#include <stdexcept>
#include <string>

// Своё исключение для ошибок работы с файлами
// (файл не открылся, не записался и т.п.).
// Наследуется от std::runtime_error, поэтому его можно поймать
// и как FileException, и как общий std::exception.
class FileException : public std::runtime_error
{
public:
    explicit FileException(const std::string &message)
        : std::runtime_error(message) {}
};

#endif // FILEEXCEPTION_H
