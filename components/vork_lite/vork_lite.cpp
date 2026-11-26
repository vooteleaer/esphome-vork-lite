#include "vork_lite.h"

#include "esphome/components/network/util.h"
#include "esphome/core/application.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include "esphome/core/preferences.h"
#include "esphome/core/version.h"
#ifdef USE_API
#include "esphome/components/api/api_server.h"
#endif

namespace esphome {
namespace vork_lite {

static const char *const TAG = "vork_lite";

namespace {

/// An ESPHome preference of any length (the library gives bytes, not types).
struct RawPref : public ESPPreferenceObject {
  explicit RawPref(const ESPPreferenceObject &o) : ESPPreferenceObject(o) {}
  bool load(void *p, size_t n) { return this->backend_ != nullptr && this->backend_->load((uint8_t *) p, n); }
  bool save(const void *p, size_t n) { return this->backend_ != nullptr && this->backend_->save((const uint8_t *) p, n); }
};

/// The node's identity, owner and start counter in ESPHome's preferences
/// (flash), each under "vork_lite_<name>".
class PrefStore : public ::vorklite::Store {
 public:
  bool load(const char *name, void *data, size_t n) override { return pref_(name, n).load(data, n); }
  void save(const char *name, const void *data, size_t n) override {
    pref_(name, n).save(data, n);
    global_preferences->sync();
  }

 private:
  static RawPref pref_(const char *name, size_t n) {
    return RawPref(global_preferences->make_preference(n, fnv1_hash(std::string("vork_lite_") + name), true));
  }
};

PrefStore s_store;

}  // namespace

void VorkLite::set_key(const std::string &hex) { this->key_bad_ = !this->node_.set_key(hex); }
void VorkLite::set_name(const std::string &name) { this->node_.set_name(name); }
void VorkLite::add_upstream(const std::string &hostport) { this->node_.add_upstream(hostport); }
void VorkLite::add_device(const std::string &hex) { this->node_.add_device(hex); }
float VorkLite::get_setup_priority() const { return setup_priority::AFTER_WIFI; }

#ifdef USE_VORK_LITE_WIREGUARD
void VorkLite::set_wireguard(wireguard::Wireguard *wg) {
  this->tunnel_ = wg;
  this->tunneled_ = true;
  this->node_.set_tunnel([wg]() { return wg->is_peer_up(); });
}
#endif

void VorkLite::setup() {
  if (this->key_bad_) {
    this->mark_failed();
    return;
  }
  if (this->node_.name().empty()) this->node_.set_name(App.get_name());
  this->node_.set_store(&s_store);
  this->node_.set_logger([](::vorklite::Level level, const char *msg) {
    switch (level) {
      case ::vorklite::Level::ERROR:
        ESP_LOGE(TAG, "%s", msg);
        break;
      case ::vorklite::Level::WARN:
        ESP_LOGW(TAG, "%s", msg);
        break;
      case ::vorklite::Level::INFO:
        ESP_LOGI(TAG, "%s", msg);
        break;
      case ::vorklite::Level::DEBUG:
        ESP_LOGD(TAG, "%s", msg);
        break;
      default:
        ESP_LOGV(TAG, "%s", msg);
        break;
    }
  });
#ifdef USE_API
  // Its native API, as ESPHome's own mDNS offers it: the owner's nodes make
  // it known on their local networks, so Home Assistant there finds it.
  this->node_.set_services([](std::vector<::vorklite::Service> &out) {
    ::vorklite::Service s;
    s.type = "_esphomelib._tcp";
    s.name = App.get_name();
    s.port = api::global_api_server->get_port();
    s.txt["mac"] = get_mac_address();
    s.txt["version"] = ESPHOME_VERSION;
    s.txt["platform"] = "ESP32";
    s.txt["board"] = ESPHOME_BOARD;
    s.txt["network"] = "wifi";
    if (!App.get_friendly_name().empty()) s.txt["friendly_name"] = App.get_friendly_name();
#ifdef USE_API_NOISE
    // Encrypted with a key, or one Home Assistant may give it (no key in the
    // YAML: HA makes one when it adds the device).
    const bool has_psk = api::global_api_server->get_noise_ctx().has_psk();
    s.txt[has_psk ? "api_encryption" : "api_encryption_supported"] = "Noise_NNpsk0_25519_ChaChaPoly_SHA256";
#ifndef USE_API_NOISE_PSK_FROM_YAML
    if (!has_psk) s.txt["api_provisioning"] = "zero-psk";
#endif
#endif
    out.push_back(s);
  });
#endif
}

void VorkLite::loop() {
  if (!this->node_.started()) {
    if (this->is_failed() || !network::is_connected()) return;
#ifdef USE_VORK_LITE_WIREGUARD
    if (this->tunneled_ && !this->tunnel_->is_peer_up()) return;
#endif
    if (!this->node_.start()) {
      this->mark_failed();
      return;
    }
  }
  this->node_.loop();
}

void VorkLite::dump_config() {
  ESP_LOGCONFIG(TAG, "vØrk Lite:");
  if (this->key_bad_) {
    ESP_LOGE(TAG, "  The key isn't 128 hex digits");
    return;
  }
  if (!this->node_.started()) {
    ESP_LOGCONFIG(TAG, "  Starts once the network is up");
    return;
  }
  auto v4 = this->node_.ipv4();
  ESP_LOGCONFIG(TAG, "  Address: %s", this->node_.address().c_str());
  ESP_LOGCONFIG(TAG, "  Name: %s", this->node_.name().c_str());
  ESP_LOGCONFIG(TAG, "  Link: %s", this->node_.link().c_str());
  ESP_LOGCONFIG(TAG, "  IPv4: %u.%u.%u.%u", v4[0], v4[1], v4[2], v4[3]);
  if (this->node_.devices() == 0) {
    ESP_LOGCONFIG(TAG, "  Owner: none yet (link it with the link above)");
  } else {
    ESP_LOGCONFIG(TAG, "  Owner's devices: %u", (unsigned) this->node_.devices());
  }
}

}  // namespace vork_lite
}  // namespace esphome
