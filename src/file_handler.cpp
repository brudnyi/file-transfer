/**
 * @file file_handler.cpp
 * @brief Реализация класса FileHandler для работы с файлами
 * @details Содержит реализацию класса FileHandler, который обеспечивает 
 * потокобезопасные операции чтения и записи файлов
 */

#include "file_handler.h"
#include <iostream>
#include <sys/stat.h>
#include <fstream>
#include <stdexcept>

namespace ft {

/**
 * @brief Конструктор по умолчанию
 * @details Инициализирует состояние объекта FileHandler с начальными значениями
 */
FileHandler::FileHandler() : isReading_(false) {
}

/**
 * @brief Деструктор
 * @details Гарантирует закрытие файла при уничтожении объекта для предотвращения утечки ресурсов
 */
FileHandler::~FileHandler() {
    closeFile();
}

/**
 * @brief Проверяет существование файла по указанному пути
 * @param filePath Путь к проверяемому файлу
 * @return true если файл существует, false в противном случае
 */
bool FileHandler::fileExists(const std::string& filePath) {
    struct stat buffer;
    return (stat(filePath.c_str(), &buffer) == 0);
}

/**
 * @brief Возвращает размер файла в байтах
 * @param filePath Путь к файлу
 * @return Размер файла в байтах или 0, если файл не существует или недоступен
 */
uint64_t FileHandler::getFileSize(const std::string& filePath) {
    struct stat buffer;
    if (stat(filePath.c_str(), &buffer) != 0) {
        return 0;
    }
    return static_cast<uint64_t>(buffer.st_size);
}

/**
 * @brief Открывает файл для чтения в бинарном режиме
 * @param filePath Путь к файлу для открытия
 * @return true при успешном открытии, false при ошибке
 * @details Метод потокобезопасен благодаря использованию мьютекса
 */
bool FileHandler::openFileForReading(const std::string& filePath) {
    std::lock_guard<std::mutex> lock(fileMutex_);
    
    // Закрываем предыдущий файл, если он был открыт
    if (file_.is_open()) {
        file_.close();
    }
    
    // Открываем файл в бинарном режиме для чтения
    file_.open(filePath, std::ios::binary | std::ios::in);
    if (!file_.is_open()) {
        return false;
    }
    
    filePath_ = filePath;
    isReading_ = true;
    return true;
}

/**
 * @brief Открывает файл для записи в бинарном режиме
 * @param filePath Путь к файлу для открытия
 * @param append Флаг режима открытия: true - добавлять данные в конец файла, false - создать новый файл
 * @return true при успешном открытии, false при ошибке
 * @details Потокобезопасен благодаря использованию мьютекса
 */
bool FileHandler::openFileForWriting(const std::string& filePath, bool append) {
    std::lock_guard<std::mutex> lock(fileMutex_);
    
    // Закрываем предыдущий файл, если он был открыт
    if (file_.is_open()) {
        file_.close();
    }
    
    // Настраиваем режим открытия файла
    std::ios_base::openmode mode = std::ios::binary | std::ios::out;
    if (append) {
        mode |= std::ios::in | std::ios::app;  // Режим добавления в конец существующего файла
    } else {
        mode |= std::ios::trunc;               // Режим создания нового файла (удаление содержимого)
    }
    
    file_.open(filePath, mode);
    if (!file_.is_open()) {
        return false;
    }
    
    filePath_ = filePath;
    isReading_ = false;
    return true;
}

/**
 * @brief Читает фрагмент данных из файла
 * @param offset Начальная позиция для чтения в файле (в байтах)
 * @param size Размер читаемого фрагмента (в байтах)
 * @return Вектор с прочитанными данными или пустой вектор в случае ошибки
 * @details Потокобезопасен благодаря использованию мьютекса
 */
std::vector<uint8_t> FileHandler::readChunk(uint64_t offset, uint32_t size) {
    std::lock_guard<std::mutex> lock(fileMutex_);
    
    // Проверяем, открыт ли файл для чтения
    if (!file_.is_open() || !isReading_) {
        return {};
    }
    
    // Перемещаем указатель чтения, если текущая позиция не совпадает с запрошенной
    if (file_.tellg() != static_cast<std::streampos>(offset)) {
        file_.seekg(offset);
        if (file_.fail()) {
            std::cerr << "Failed to seek to position " << offset << std::endl;
            return {};
        }
    }
    
    // Читаем данные в буфер
    std::vector<uint8_t> buffer(size);
    file_.read(reinterpret_cast<char*>(buffer.data()), size);
    
    // Корректируем размер буфера, если было прочитано меньше данных, чем запрошено
    std::streamsize bytesRead = file_.gcount();
    if (bytesRead < static_cast<std::streamsize>(size)) {
        buffer.resize(bytesRead);
    }
    
    return buffer;
}

/**
 * @brief Записывает фрагмент данных в файл
 * @param offset Начальная позиция для записи в файле (в байтах)
 * @param data Вектор байтов с данными для записи
 * @return true при успешной записи, false при ошибке
 * @details Потокобезопасен благодаря использованию мьютекса
 */
bool FileHandler::writeChunk(uint64_t offset, const std::vector<uint8_t>& data) {
    std::lock_guard<std::mutex> lock(fileMutex_);
    
    // Проверяем, открыт ли файл для записи
    if (!file_.is_open() || isReading_) {
        return false;
    }
    
    // Перемещаем указатель записи, если текущая позиция не совпадает с запрошенной
    if (file_.tellp() != static_cast<std::streampos>(offset)) {
        file_.seekp(offset);
        if (file_.fail()) {
            std::cerr << "Failed to seek to position " << offset << std::endl;
            return false;
        }
    }
    
    // Записываем данные из буфера в файл
    file_.write(reinterpret_cast<const char*>(data.data()), data.size());
    file_.flush();  // Сбрасываем буферы на диск
    
    return !file_.fail();
}

/**
 * @brief Закрывает открытый файл и очищает путь к файлу
 * @details Потокобезопасен благодаря использованию мьютекса
 */
void FileHandler::closeFile() {
    std::lock_guard<std::mutex> lock(fileMutex_);
    
    if (file_.is_open()) {
        file_.close();
    }
    
    filePath_.clear();
}

/**
 * @brief Возвращает текущий путь к открытому файлу
 * @return Строка с путем к файлу
 */
std::string FileHandler::getFilePath() const {
    return filePath_;
}

/**
 * @brief Вычисляет процент выполнения операции передачи файла
 * @param currentOffset Текущая позиция в файле (в байтах)
 * @param totalSize Общий размер файла (в байтах)
 * @return Значение от 0 до 100, представляющее процент завершения
 */
float FileHandler::calculateProgress(uint64_t currentOffset, uint64_t totalSize) const {
    if (totalSize == 0) {
        return 0.0f;  // Избегаем деления на ноль
    }
    
    return (static_cast<float>(currentOffset) / static_cast<float>(totalSize)) * 100.0f;
}

} // namespace ft