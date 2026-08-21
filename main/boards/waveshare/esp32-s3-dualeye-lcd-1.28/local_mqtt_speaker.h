#pragma once

#include <string>
#include <functional>
#include <memory>
#include <atomic>

#include <mqtt_client.h>
#include <esp_timer.h>

class LocalMqttSpeaker {
public:
    using OnTextCallback = std::function<void(const std::string& text)>;

    LocalMqttSpeaker(const std::string& broker_address, int broker_port,
                     const std::string& topic, OnTextCallback callback);
    ~LocalMqttSpeaker();

    void Start();

private:
    static void MqttEventHandler(void* handler_args, esp_event_base_t base, int32_t event_id, void* event_data);

    void RetryStart();

    std::string broker_address_;
    int broker_port_;
    std::string topic_;
    OnTextCallback callback_;
    std::shared_ptr<std::atomic<bool>> alive_;
    esp_mqtt_client_handle_t client_ = nullptr;
    esp_timer_handle_t retry_timer_ = nullptr;
    int retry_count_ = 0;
};
