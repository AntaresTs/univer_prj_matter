#include <iostream>
#include <string>
#include <vector>
#include <functional>
#include <stdexcept>

#include <cpr/cpr.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json.hpp>
#include <string_view>

using json = nlohmann::json;

const std::string SERVER_URL = ""
const std::string MODEL_NAME = ""
const std::string SYSTEM_PROMPT = R"(Ты удобный агент созданый для помощи пользователю)"

/**
 * @brief функция для обработки инструментов
 */
std::string execute_tool(const std::string& tool_name, const std::string& arguments) {
    json args = json::parse(arguments);
    
    if (tool_name == "print_to_console") {
        //return tool_print_to_console(args);
    }
    
    return "Ошибка: Инструмент не найден.";
}

/**
 * @brief Функция для отправки сообщения
 */
json send_messege(const json& messages, const json& tools){
    json payload = {
        {"model", MODEL_NAME},
        {"messages", messages},
        {"tools", tools},
        {"tool_choice", "auto"}
    }

    cpr::Response r = cpr::Post(
        cpr::Url(SERVER_URL),
        cpr::Body(payload.dump()),
        cpr::Header{{"Content-Type", "application/json"}}
    );

    if(r.status_code != 200){
        throw std::runtime_error("Ошибка HTTP запроса: " + std::to_string(r.status_code) + "\nТело ответа: " + r.text);
    }

    return json::parse(r.text);
}


json messege_request(const std::string& user_input, const json& tools){

    json messages = json:array();

    messages.push_back({
        {"role", "system"},
        {"content", SYSTEM_PROMPT}
    });

    messages.push_back({
        {"role", "user"},
        {"content", user_input}
    });

    int count = 10;
    while(true){
        json resp = send_messege(messages, tools);
        json choice = resp["choices"][0];
        json message = choice["message"];
        std::string finish_reason = choice.value("finish_reason", "");

        messages.push_back(message);

        if(finish_reason == "tool_calls" && message.contains("tool_calls")){
            json tool_calls = message["tool_calls"];

            for(const auto& tc : tool_calls){
                std::string tool_call_id = tc["id"];
                std::string func_name = tc["function"]["name"];
                std::string func_args = tc["function"]["arguments"];
                
                std::string tool_result = execute_tool(func_name, func_args);

                // Добавляем результат инструмента в историю текущего запроса
                json tool_message = {
                    {"role", "tool"},
                    {"tool_call_id", tool_call_id},
                    {"content", tool_result}
                };
                messages.push_back(tool_message);
                
            }

            continue;
        }

        // Финальный ответ без вызова инструментов
        return message.value("content", "");
    }
}
