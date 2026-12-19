/**
 * @file main.cpp
 * @brief Пример одиночных запросов к llama.cpp серверу с поддержкой Tool Calling.
 * 
 * Каждый запрос к модели является независимым (без накопления истории чата).
 * Программа работает в цикле, ожидая ввода пользователя, пока не будет введена
 * команда выхода.
 */

#include <iostream>
#include <string>
#include <vector>
#include <functional>
#include <stdexcept>

#include <cpr/cpr.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

// ============================================================================
// Конфигурация
// ============================================================================

/** @brief URL эндпоинта llama.cpp сервера (OpenAI-совместимый API) */
const std::string SERVER_URL = "http://192.168.0.78:8080/v1/chat/completions";
/** @brief Имя модели */
const std::string MODEL_NAME = "local-model";

// ============================================================================
// Определение инструментов (Tools)
// ============================================================================

/**
 * @brief Формирует JSON-схему для доступных инструментов.
 * 
 * Для добавления нового инструмента достаточно добавить новый элемент в массив.
 * Системный промпт при этом менять не требуется.
 * 
 * @return json массив с описанием инструментов.
 */
json get_tools_schema() {
    return json::array({
        {
            {
                "type", "function"
            },
            {
                "function", {
                    {
                        "name", "print_to_console"
                    },
                    {
                        "description", "Выводит переданное сообщение в стандартный поток вывода (консоль)."
                    },
                    {
                        "parameters", {
                            {
                                "type", "object"
                            },
                            {
                                "properties", {
                                    {
                                        "message", {
                                            {
                                                "type", "string"
                                            },
                                            {
                                                "description", "Текст сообщения для вывода в консоль"
                                            }
                                        }
                                    }
                                }
                            },
                            {
                                "required", json::array({"message"})
                            }
                        }
                    }
                }
            }
        }
    });
}

// ============================================================================
// Реализация инструментов
// ============================================================================

/**
 * @brief Выполняет инструмент "print_to_console".
 * @param args JSON-объект с аргументами (должен содержать ключ "message").
 * @return Строка с результатом выполнения для отправки обратно в модель.
 */
std::string tool_print_to_console(const json& args) {
    std::string message = args.value("message", "[Пустое сообщение]");
    std::cout << "\n\033[32m[ИНСТРУМЕНТ]: " << message << "\033[0m\n" << std::endl;
    return "Сообщение успешно выведено в консоль.";
}

/**
 * @brief Диспетчер инструментов. Вызывает нужную C++ функцию по имени из JSON.
 * @param tool_name Имя вызываемого инструмента.
 * @param arguments Строка JSON с аргументами.
 * @return Результат выполнения инструмента.
 */
std::string execute_tool(const std::string& tool_name, const std::string& arguments) {
    json args = json::parse(arguments);
    
    if (tool_name == "print_to_console") {
        return tool_print_to_console(args);
    }
    
    return "Ошибка: Инструмент не найден.";
}

// ============================================================================
// Сетевое взаимодействие
// ============================================================================

/**
 * @brief Отправляет одиночный запрос к llama.cpp серверу.
 * 
 * Запрос не содержит истории чата — только системный промпт и текущее сообщение
 * пользователя. Если в процессе обработки были вызваны инструменты, их результаты
 * также добавляются в этот же запрос для получения финального ответа.
 * 
 * @param messages История сообщений для текущего запроса.
 * @param tools Схема доступных инструментов.
 * @return JSON-ответ от сервера.
 * @throws std::runtime_error если запрос завершился с ошибкой.
 */
json send_chat_completion_request(const json& messages, const json& tools) {
    json payload = {
        {
            "model", MODEL_NAME
        },
        {
            "messages", messages
        },
        {
            "tools", tools
        },
        {
            "tool_choice", "auto"
        }
    };

    cpr::Response r = cpr::Post(
        cpr::Url{SERVER_URL},
        cpr::Body{payload.dump()},
        cpr::Header{{"Content-Type", "application/json"}}
    );

    if (r.status_code != 200) {
        throw std::runtime_error("Ошибка HTTP запроса: " + std::to_string(r.status_code) + 
                                 "\nТело ответа: " + r.text);
    }

    return json::parse(r.text);
}

// ============================================================================
// Основная логика одиночного запроса
// ============================================================================

/**
 * @brief Обрабатывает одиночный запрос с возможным циклом вызова инструментов.
 * 
 * Формирует временную историю сообщений для текущего запроса (system + user),
 * отправляет её на сервер и обрабатывает возможные вызовы инструментов до
 * получения финального текстового ответа.
 * 
 * @param user_input Текст сообщения пользователя.
 * @param tools Схема инструментов.
 * @return Финальный текстовый ответ ассистента.
 */
std::string process_single_request(const std::string& user_input, const json& tools) {
    // Формируем историю сообщений только для текущего запроса
    json messages = json::array();
    
    // Нейтральный системный промпт без упоминания конкретных инструментов
    messages.push_back({
        {
            "role", "system"
        },
        {
            "content", "Ты полезный ассистент."
        }
    });
    
    // Сообщение пользователя
    messages.push_back({
        {
            "role", "user"
        },
        {
            "content", user_input
        }
    });

    // Цикл обработки вызовов инструментов
    while (true) {
        json response = send_chat_completion_request(messages, tools);
        json choice = response["choices"][0];
        json message = choice["message"];
        std::string finish_reason = choice.value("finish_reason", "");

        // Добавляем ответ ассистента в текущую историю запроса
        messages.push_back(message);

        // Если модель завершила генерацию и вызвала инструменты
        if (finish_reason == "tool_calls" && message.contains("tool_calls")) {
            json tool_calls = message["tool_calls"];
            
            for (const auto& tc : tool_calls) {
                std::string tool_call_id = tc["id"];
                std::string func_name = tc["function"]["name"];
                std::string func_args = tc["function"]["arguments"];

                std::cout << "\033[33m[Вызов инструмента]: " << func_name << "\033[0m\n";
                
                // Выполняем инструмент
                std::string tool_result = execute_tool(func_name, func_args);

                // Добавляем результат инструмента в историю текущего запроса
                json tool_message = {
                    {
                        "role", "tool"
                    },
                    {
                        "tool_call_id", tool_call_id
                    },
                    {
                        "content", tool_result
                    }
                };
                messages.push_back(tool_message);
            }
            // Продолжаем цикл, чтобы модель сгенерировала финальный ответ
            continue; 
        }

        // Финальный ответ без вызова инструментов
        return message.value("content", "");
    }
}

// ============================================================================
// Точка входа
// ============================================================================

/**
 * @brief Главная функция. Инициализирует инструменты и запускает основной цикл.
 * @return 0 при успешном завершении.
 */
int main() {
    std::cout << "=== Одиночные запросы к LLaMA.cpp (с поддержкой инструментов) ===\n";
    std::cout << "Введите 'exit' или 'quit' для завершения.\n\n";

    // Получаем схему инструментов один раз при инициализации
    json tools = get_tools_schema();

    std::string user_input;
    while (true) {
        std::cout << "\033[36mВы: \033[0m";
        if (!std::getline(std::cin, user_input)) break;

        if (user_input == "exit" || user_input == "quit") {
            std::cout << "Завершение работы.\n";
            break;
        }

        if (user_input.empty()) continue;

        try {
            // Выполняем одиночный запрос (без накопления истории)
            std::string assistant_reply = process_single_request(user_input, tools);
            
            // Выводим надпись ассистента только после получения ответа
            std::cout << "\033[35mАссистент: \033[0m" << assistant_reply << "\n\n";
        } 
        catch (const std::exception& e) {
            std::cerr << "\n\033[31m[Ошибка]: " << e.what() << "\033[0m\n\n";
        }
    }

    return 0;
}
