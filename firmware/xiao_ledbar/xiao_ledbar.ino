#include <Arduino.h>
#include <Zigbee.h>
#include <Preferences.h>
#include "esp_zigbee_attribute.h"
#include "esp_ota_ops.h"
#include "config.h"
#include "power_state.h"
#include "version.h"

#ifndef ZIGBEE_MODE_ZCZR
#error "Build with ZigbeeMode=zczr (router)"
#endif

// Confirm an OTA image only after application setup has succeeded.
extern "C" bool verifyRollbackLater(void) { return true; }

class LedbarLight : public ZigbeeDimmableLight {
public:
  explicit LedbarLight(uint8_t endpoint) : ZigbeeDimmableLight(endpoint) {}
  void configureFirmwareInfo() {
    auto *basic = esp_zb_cluster_list_get_cluster(
        _cluster_list, ESP_ZB_ZCL_CLUSTER_ID_BASIC, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
    static char buildId[] = LEDBAR_ZCL_SW_BUILD_ID;
    static char dateCode[] = LEDBAR_ZCL_BUILD_DATE;
    ESP_ERROR_CHECK(esp_zb_basic_cluster_add_attr(basic, ESP_ZB_ZCL_ATTR_BASIC_SW_BUILD_ID, buildId));
    ESP_ERROR_CHECK(esp_zb_basic_cluster_add_attr(basic, ESP_ZB_ZCL_ATTR_BASIC_DATE_CODE_ID, dateCode));
  }
  void configureStartup(uint8_t behavior) {
    auto *onOff = esp_zb_cluster_list_get_cluster(
        _cluster_list, ESP_ZB_ZCL_CLUSTER_ID_ON_OFF, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
    ESP_ERROR_CHECK(esp_zb_on_off_cluster_add_attr(
        onOff, ESP_ZB_ZCL_ATTR_ON_OFF_START_UP_ON_OFF, &behavior));
  }
  void configureAntenna(uint8_t antenna) {
    auto *settings = esp_zb_zcl_attr_list_create(SETTINGS_CLUSTER);
    ESP_ERROR_CHECK(esp_zb_custom_cluster_add_custom_attr(
        settings, ANTENNA_ATTRIBUTE, ESP_ZB_ZCL_ATTR_TYPE_8BIT_ENUM,
        ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &antenna));
    ESP_ERROR_CHECK(esp_zb_cluster_list_add_custom_cluster(
        _cluster_list, settings, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE));
  }
};

LedbarLight light(LIGHT_ENDPOINT);
Preferences preferences;
PowerState::Saved savedPowerState{PowerState::Off, false, 254};
uint8_t powerOnBehavior = PowerState::Off;
uint8_t selectedAntenna = 0;
uint8_t appliedAntenna = 0;
volatile bool otaRunning = false;
portMUX_TYPE outputMux = portMUX_INITIALIZER_UNLOCKED;
bool requestedState = false;
uint8_t requestedLevel = 254;
uint16_t identifySeconds = 0;
uint32_t identifyUpdatedAt = 0;

void applyAntenna(uint8_t antenna) {
  pinMode(ANTENNA_ENABLE_PIN, OUTPUT);
  digitalWrite(ANTENNA_ENABLE_PIN, LOW);
  pinMode(ANTENNA_SELECT_PIN, OUTPUT);
  digitalWrite(ANTENNA_SELECT_PIN, antenna == 1 ? HIGH : LOW);
  appliedAntenna = antenna;
  Serial.printf("Antenna: %s\n", antenna == 1 ? "external" : "internal");
}

void onOTAState(bool active) {
  otaRunning = active;
  Serial.println(active ? "OTA: started" : "OTA: transfer ended");
}

// Zigbee callbacks run on another task. Only pass state here; drive hardware
// from loop(), including during transitions and commands from bound remotes.
void onLightChange(bool state, uint8_t level) {
  portENTER_CRITICAL(&outputMux);
  requestedState = state;
  requestedLevel = min<uint8_t>(level, 254);
  portEXIT_CRITICAL(&outputMux);
}

void onIdentify(uint16_t seconds) {
  portENTER_CRITICAL(&outputMux);
  identifySeconds = seconds;
  identifyUpdatedAt = millis();
  portEXIT_CRITICAL(&outputMux);
}

void setup() {
  Serial.begin(115200);
  pinMode(IDENTIFY_PIN, OUTPUT);
  digitalWrite(IDENTIFY_PIN, IDENTIFY_ACTIVE_LOW ? HIGH : LOW);
  pinMode(RESET_BUTTON_PIN, INPUT_PULLUP);
  if (!ledcAttach(STRIP_PIN, PWM_FREQUENCY, PWM_RESOLUTION)) {
    Serial.println("ERROR: PWM initialization failed");
    while (true) delay(1000);
  }
  ledcWrite(STRIP_PIN, 0);

  if (!preferences.begin("ledbar", false)) {
    Serial.println("ERROR: power-state storage initialization failed");
    while (true) delay(1000);
  }
  savedPowerState = PowerState::decode(preferences.getUInt("power", 0));
  selectedAntenna = preferences.getUChar("antenna", 0) == 1 ? 1 : 0;
  applyAntenna(selectedAntenna);
  light.configureAntenna(selectedAntenna);
  powerOnBehavior = savedPowerState.behavior;
  light.configureStartup(powerOnBehavior);
  light.setManufacturerAndModel("DIY", "xiao-ledbar");
  light.configureFirmwareInfo();
  light.setVersion(LEDBAR_APP_VERSION);
  light.setHardwareVersion(LEDBAR_OTA_HW_VERSION);
  light.setPowerSource(ZB_POWER_SOURCE_MAINS);
  light.onLightChange(onLightChange);
  light.onIdentify(onIdentify);
  if (!light.addOTAClient(LEDBAR_OTA_FILE_VERSION, LEDBAR_OTA_FILE_VERSION,
                          LEDBAR_OTA_HW_VERSION, LEDBAR_OTA_MANUFACTURER,
                          LEDBAR_OTA_IMAGE_TYPE, 50)) {
    Serial.println("ERROR: OTA client initialization failed");
    while (true) delay(1000);
  }
  light.onOTAStateChange(onOTAState);
  // Keep bindings under coordinator/user control; do not auto-bind a remote.
  light.setManualBinding(true);
  Zigbee.addEndpoint(&light);
  if (!Zigbee.begin(ZIGBEE_ROUTER)) {
    Serial.println("ERROR: Zigbee initialization failed");
    delay(5000);
    ESP.restart();
  }
  const bool bootState = PowerState::bootOn(savedPowerState);
  light.setLight(bootState, savedPowerState.level);
  Serial.printf("Power restore: behavior=%u state=%s level=%u\n",
                powerOnBehavior, bootState ? "ON" : "OFF", savedPowerState.level);
  Serial.println("xiao-ledbar: router started, endpoint 1; waiting for network");
  Serial.printf("Firmware: %s; build date: %s\n", LEDBAR_VERSION, LEDBAR_BUILD_DATE);
  Serial.printf("OTA: version=0x%08lx manufacturer=0x%04x image=0x%04x\n",
                (unsigned long)LEDBAR_OTA_FILE_VERSION, LEDBAR_OTA_MANUFACTURER,
                LEDBAR_OTA_IMAGE_TYPE);
  esp_ota_img_states_t imageState;
  if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &imageState) == ESP_OK &&
      imageState == ESP_OTA_IMG_PENDING_VERIFY) {
    ESP_ERROR_CHECK(esp_ota_mark_app_valid_cancel_rollback());
    Serial.println("OTA: new image confirmed after successful startup");
  }
}

void loop() {
  const uint32_t now = millis();
  bool state;
  uint8_t level;
  uint16_t identifyTime;
  uint32_t identifyAt;
  portENTER_CRITICAL(&outputMux);
  state = requestedState;
  level = requestedLevel;
  identifyTime = identifySeconds;
  identifyAt = identifyUpdatedAt;
  portEXIT_CRITICAL(&outputMux);

  // Read the standard writable StartUpOnOff attribute, also used by Z2M's
  // power_on_behavior converter. Access to the Zigbee attribute is locked.
  static uint32_t lastPolicyRead = 0;
  static uint32_t antennaChangedAt = 0;
  if ((uint32_t)(now - lastPolicyRead) >= 50) {
    lastPolicyRead = now;
    esp_zb_lock_acquire(portMAX_DELAY);
    auto *attribute = esp_zb_zcl_get_attribute(
        LIGHT_ENDPOINT, ESP_ZB_ZCL_CLUSTER_ID_ON_OFF, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE,
        ESP_ZB_ZCL_ATTR_ON_OFF_START_UP_ON_OFF);
    if (attribute && attribute->data_p) {
      const uint8_t value = *static_cast<uint8_t *>(attribute->data_p);
      if (PowerState::valid(value)) powerOnBehavior = value;
    }
    auto *antennaAttribute = esp_zb_zcl_get_attribute(
        LIGHT_ENDPOINT, SETTINGS_CLUSTER, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE, ANTENNA_ATTRIBUTE);
    if (antennaAttribute && antennaAttribute->data_p) {
      const uint8_t antenna = *static_cast<uint8_t *>(antennaAttribute->data_p);
      if (antenna <= 1 && antenna != selectedAntenna) {
        selectedAntenna = antenna;
        antennaChangedAt = now;
      } else if (antenna > 1) {
        esp_zb_zcl_set_attribute_val(LIGHT_ENDPOINT, SETTINGS_CLUSTER,
            ESP_ZB_ZCL_CLUSTER_SERVER_ROLE, ANTENNA_ATTRIBUTE, &selectedAntenna, false);
      }
    }
    esp_zb_lock_release();
  }

  // Give the Zigbee write response time to leave using the old antenna.
  // Do not change the radio path during an OTA transfer.
  static uint8_t savedAntenna = appliedAntenna;
  if ((uint32_t)(now - antennaChangedAt) >= 1000) {
    bool stored = savedAntenna == selectedAntenna;
    if (!stored && preferences.putUChar("antenna", selectedAntenna) == 1) {
      savedAntenna = selectedAntenna;
      stored = true;
    }
    if (stored && !otaRunning && appliedAntenna != selectedAntenna) applyAntenna(selectedAntenna);
  }

  // On/off and policy changes are saved immediately. Coalesce level changes
  // during dimming: 500 ms after settling, or every 5 s during a long fade.
  static uint8_t lastObservedLevel = level;
  static uint32_t levelChangedAt = now;
  static uint32_t lastSaveAt = now;
  if (level != lastObservedLevel) {
    lastObservedLevel = level;
    levelChangedAt = now;
  }
  const PowerState::Saved current{powerOnBehavior, state, level};
  if (PowerState::encode(current) != PowerState::encode(savedPowerState) &&
      (state != savedPowerState.on || powerOnBehavior != savedPowerState.behavior ||
       (uint32_t)(now - levelChangedAt) >= 500 || (uint32_t)(now - lastSaveAt) >= 5000)) {
    if (preferences.putUInt("power", PowerState::encode(current)) == sizeof(uint32_t)) {
      savedPowerState = current;
      lastSaveAt = now;
      Serial.printf("Power state saved: behavior=%u state=%s level=%u\n",
                    powerOnBehavior, state ? "ON" : "OFF", level);
    } else {
      Serial.println("ERROR: failed to save power state");
    }
  }

  const uint32_t maxDuty = (1UL << PWM_RESOLUTION) - 1;
  const uint32_t duty = state ? (level * maxDuty + 127) / 254 : 0;
  static uint32_t lastDuty = UINT32_MAX;
  if (duty != lastDuty) {
    ledcWrite(STRIP_PIN, duty);
    lastDuty = duty;
    Serial.printf("Light: %s level=%u duty=%lu\n", state ? "ON" : "OFF", level, (unsigned long)duty);
  }

  const bool identifying = identifyTime && (uint32_t)(now - identifyAt) < uint32_t(identifyTime) * 1000;
  const bool ledOn = identifying && ((now / 250) % 2 == 0);
  digitalWrite(IDENTIFY_PIN, ledOn != IDENTIFY_ACTIVE_LOW ? HIGH : LOW);

  // Factory reset remains available even before joining a network.
  static bool buttonHeld = false;
  static uint32_t buttonSince = 0;
  if (digitalRead(RESET_BUTTON_PIN) == LOW) {
    if (!buttonHeld) {
      buttonHeld = true;
      buttonSince = now;
    } else if ((uint32_t)(now - buttonSince) >= 5000 && !otaRunning) {
      Serial.println("Factory reset: forgetting Zigbee network");
      preferences.clear();
      Serial.flush();
      Zigbee.factoryReset();
    }
  } else {
    // Hold 2-5 seconds then release to recover internal antenna without
    // forgetting the network. A 5-second hold still performs factory reset.
    if (buttonHeld && (uint32_t)(now - buttonSince) >= 2000 &&
        (uint32_t)(now - buttonSince) < 5000 && !otaRunning) {
      selectedAntenna = 0;
      esp_zb_lock_acquire(portMAX_DELAY);
      esp_zb_zcl_set_attribute_val(LIGHT_ENDPOINT, SETTINGS_CLUSTER,
          ESP_ZB_ZCL_CLUSTER_SERVER_ROLE, ANTENNA_ATTRIBUTE, &selectedAntenna, false);
      esp_zb_lock_release();
      if (preferences.putUChar("antenna", 0) == 1) savedAntenna = 0;
      applyAntenna(0);
    }
    buttonHeld = false;
  }

  static bool wasConnected = false;
  const bool connected = Zigbee.connected();
  if (connected != wasConnected) {
    Serial.println(connected ? "Zigbee: joined network" : "Zigbee: disconnected, rejoining");
    wasConnected = connected;
    if (connected) light.requestOTAUpdate();
  }
  delay(10);
}
