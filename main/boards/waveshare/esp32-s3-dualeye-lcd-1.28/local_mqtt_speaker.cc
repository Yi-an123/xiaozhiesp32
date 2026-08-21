#include "local_mqtt_speaker.h"
#include <esp_log.h>

#define TAG "LocalMqttSpeaker"

LocalMqttSpeaker::LocalMqttSpeaker(const std::string& broker_address, int broker_port,
                                   const std::string& topic, OnTextCallback callback)
    : broker_address_(broker_address)
    , broker_port_(broker_port)
    , topic_(topic)
    , callback_(std::move(callback))
    , alive_(std::make_shared<std::atomic<bool>>(true)) {
}

LocalMqttSpeaker::~LocalMqttSpeaker() {
    *alive_ = false;
    if (retry_timer_ != nullptr) {
        esp_timer_stop(retry_timer_);
        esp_timer_delete(retry_timer_);
    }
    if (client_ != nullptr) {
        esp_mqtt_client_stop(client_);
        esp_mqtt_client_destroy(client_);
    }
}

void LocalMqttSpeaker::Start() {
    if (client_ != nullptr) {
        return;
    }
    esp_mqtt_client_config_t cfg = {};
    cfg.task.stack_size = 2048;
    cfg.buffer.size = 512;
    cfg.buffer.out_size = 512;
    cfg.broker.address.hostname = broker_address_.c_str();
    cfg.broker.address.port = broker_port_;
    cfg.broker.address.transport = MQTT_TRANSPORT_OVER_TCP;
    cfg.credentials.client_id = "xiaozhi-speaker";
    cfg.credentials.username = "";
    cfg.credentials.authentication.password = "";
    cfg.session.keepalive = 60;
    cfg.session.disable_clean_session = false;

    client_ = esp_mqtt_client_init(&cfg);
    if (client_ == nullptr) {
        ESP_LOGE(TAG, "Failed to init local MQTT client, will retry");
        RetryStart();
        return;
    }

    esp_mqtt_client_register_event(client_, MQTT_EVENT_ANY, MqttEventHandler, this);
    esp_err_t ret = esp_mqtt_client_start(client_);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start local MQTT client (error=%s), will retry", esp_err_to_name(ret));
        esp_mqtt_client_destroy(client_);
        client_ = nullptr;
        RetryStart();
    }
}

void LocalMqttSpeaker::RetryStart() {
    if (retry_count_ >= 30) {
        ESP_LOGE(TAG, "Local MQTT client failed to start after 30 attempts");
        return;
    }
    retry_count_++;
    if (retry_timer_ != nullptr) {
        esp_timer_stop(retry_timer_);
        esp_timer_delete(retry_timer_);
        retry_timer_ = nullptr;
    }
    esp_timer_create_args_t args = {
        .callback = [](void* arg) {
            auto self = static_cast<LocalMqttSpeaker*>(arg);
            self->Start();
        },
        .arg = this,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "mqtt_retry",
        .skip_unhandled_events = true,
    };
    if (esp_timer_create(&args, &retry_timer_) == ESP_OK) {
        esp_timer_start_once(retry_timer_, 5000 * 1000);  // retry after 5s
    }
}

void LocalMqttSpeaker::MqttEventHandler(void* handler_args, esp_event_base_t base, int32_t event_id, void* event_data) {
    auto self = static_cast<LocalMqttSpeaker*>(handler_args);
    if (!self->alive_->load()) return;

    auto event = static_cast<esp_mqtt_event_t*>(event_data);
    switch (event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "Connected to local MQTT broker, subscribing to %s", self->topic_.c_str());
        esp_mqtt_client_subscribe_single(self->client_, self->topic_.c_str(), 0);
        break;
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW(TAG, "Disconnected from local MQTT broker");
        break;
    case MQTT_EVENT_DATA:
        if (event->data_len == event->total_data_len) {
            std::string text(event->data, event->data_len);
            ESP_LOGI(TAG, "Received message on topic %s: %s", event->topic ? event->topic : "", text.c_str());
            if (self->callback_) {
                self->callback_(text);
            }
        }
        break;
    default:
        break;
    }
}
