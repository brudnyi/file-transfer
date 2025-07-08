/**
 * @file protocol.cpp
 * @brief Реализация функциональности протокола передачи данных между клиентом и сервером
 * @details Содержит реализацию методов для сериализации и десериализации сообщений, 
 * форматирования ошибок и расчета контрольных сумм
 */

#include "protocol.h"
#include <cstring>
#include <fstream>
#include <algorithm>
#include <iostream>

namespace ft {

/**
 * @brief Метод сериализации сообщения протокола в бинарный формат для передачи по сети
 * @param cmd Код команды, определяющий тип сообщения
 * @param data Указатель на данные полезной нагрузки
 * @param dataSize Размер данных полезной нагрузки в байтах
 * @return Вектор байтов, готовый для отправки по сети
 */
std::vector<uint8_t> Protocol::serializeMessage(CommandCode cmd, const void* data, size_t dataSize) {
    std::vector<uint8_t> buffer;
    
    // Расчет общего размера сообщения (заголовок + полезная нагрузка)
    size_t totalSize = sizeof(ProtocolHeader) + dataSize;
    buffer.resize(totalSize);
    
    // Заполнение полей заголовка
    ProtocolHeader header;
    header.magic = 0x46545033; // "FTP3" в шестнадцатеричном формате
    header.version = 1;
    header.command = cmd;
    header.payloadSize = static_cast<uint32_t>(dataSize);
    
    // Копирование заголовка в буфер
    std::memcpy(buffer.data(), &header, sizeof(ProtocolHeader));
    
    // Копирование полезной нагрузки в буфер, если она есть
    if (data && dataSize > 0) {
        std::memcpy(buffer.data() + sizeof(ProtocolHeader), data, dataSize);
    }
    
    return buffer;
}

/**
 * @brief Метод разбора заголовка протокола из полученных данных
 * @param data Вектор байтов, содержащий полученное сообщение
 * @param header Ссылка на структуру заголовка для заполнения
 * @return true если заголовок успешно разобран и корректен, false в случае ошибки
 * @details Проверяет валидность магического числа и версии протокола
 */
bool Protocol::parseHeader(const std::vector<uint8_t>& data, ProtocolHeader& header) {
    // Проверка, достаточно ли данных для извлечения заголовка
    if (data.size() < sizeof(ProtocolHeader)) {
        return false;
    }
    
    // Копирование заголовка из буфера
    std::memcpy(&header, data.data(), sizeof(ProtocolHeader));
    
    // Проверка магического числа для идентификации протокола
    if (header.magic != 0x46545033) {
        return false;
    }
    
    // Проверка версии протокола
    if (header.version != 1) {
        return false;
    }
    
    return true;
}

/**
 * @brief Метод форматирования сообщения об ошибке в соответствии с протоколом
 * @param code Код статуса ошибки
 * @param message Текстовое описание ошибки
 * @return Готовое сообщение в виде строки, которое можно отправить клиенту
 */
std::string Protocol::formatErrorMessage(StatusCode code, const std::string& message) {
    // Усечение сообщения, если оно превышает максимально допустимую длину
    std::string truncatedMessage = message;
    if (truncatedMessage.length() >= 256) {
        truncatedMessage = truncatedMessage.substr(0, 255);
    }
    
    // Создание и заполнение структуры сообщения об ошибке
    ErrorMessage errorMsg;
    errorMsg.code = code;
    std::memset(errorMsg.message, 0, sizeof(errorMsg.message));
    std::memcpy(errorMsg.message, truncatedMessage.c_str(), truncatedMessage.length());
    
    // Сериализация сообщения в бинарный формат
    std::vector<uint8_t> serialized = serializeMessage(CommandCode::ERROR, &errorMsg, sizeof(ErrorMessage));
    return std::string(reinterpret_cast<char*>(serialized.data()), serialized.size());
}

/**
 * @brief Преобразование кода статуса в человекочитаемое текстовое описание
 * @param code Код статуса для преобразования
 * @return Строковое представление кода статуса
 * @details Используется для формирования сообщений пользователю и логирования
 */
std::string Protocol::getStatusCodeString(StatusCode code) {
    switch (code) {
        case StatusCode::SUCCESS:
            return "Success";
        case StatusCode::FILE_NOT_FOUND:
            return "File not found";
        case StatusCode::ACCESS_DENIED:
            return "Access denied";
        case StatusCode::INTERNAL_ERROR:
            return "Internal error";
        case StatusCode::INVALID_RESUME_POSITION:
            return "Invalid resume position";
        default:
            return "Unknown status code";
    }
}

/**
 * @brief Преобразование кода команды в человекочитаемое текстовое описание
 * @param code Код команды для преобразования
 * @return Строковое представление кода команды
 * @details Используется для диагностики и логирования обмена сообщениями
 */
std::string Protocol::getCommandCodeString(CommandCode code) {
    switch (code) {
        case CommandCode::REQUEST_FILE:
            return "Request File";
        case CommandCode::FILE_STATUS:
            return "File Status";
        case CommandCode::FILE_INFO:
            return "File Info";
        case CommandCode::REQUEST_CHUNK:
            return "Request Chunk";
        case CommandCode::FILE_CHUNK:
            return "File Chunk";
        case CommandCode::RESUME_TRANSFER:
            return "Resume Transfer";
        case CommandCode::TRANSFER_COMPLETE:
            return "Transfer Complete";
        case CommandCode::ERROR:
            return "Error";
        default:
            return "Unknown command code";
    }
}

/**
 * @brief Вычисление контрольной суммы файла с использованием алгоритма DJB2
 * @param filePath Путь к файлу, для которого нужно вычислить контрольную сумму
 * @return Вычисленная контрольная сумма файла
 * @details Используется для проверки целостности переданных файлов
 */
uint32_t Protocol::calculateChecksum(const std::string& filePath) {
    // Открытие файла в бинарном режиме
    std::ifstream file(filePath, std::ios::binary);
    if (!file) {
        return 0;  // Возвращаем 0, если файл не удалось открыть
    }
    
    uint32_t checksum = 0;
    constexpr size_t bufferSize = 8192;  // Размер буфера для чтения файла
    char buffer[bufferSize];
    
    // Чтение файла по частям и расчет контрольной суммы
    while (file) {
        file.read(buffer, bufferSize);
        std::streamsize count = file.gcount();
        
        if (count <= 0) {
            break;  // Выход, если нечего читать
        }
        
        // Обновление контрольной суммы для каждого байта данных
        for (std::streamsize i = 0; i < count; ++i) {
            checksum = ((checksum << 5) + checksum) + static_cast<uint8_t>(buffer[i]); // DJB2 hash
        }
    }
    
    return checksum;
}

} // namespace ft