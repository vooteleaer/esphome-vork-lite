#pragma once

#include <string>

#include <vork_lite/node.h>

#include "esphome/core/component.h"
#include "esphome/core/defines.h"
#ifdef USE_VORK_LITE_WIREGUARD
#include "esphome/components/wireguard/wireguard.h"
#endif

namespace esphome {
namespace vork_lite {

/// This device as a Lite node of vØrk (the vork-lite library's Node): its
/// identity and owner kept in ESPHome's preferences, its log in ESPHome's,
/// and its native API named to the owner's devices for Home Assistant.
class VorkLite : public Component {
 public:
  void set_key(const std::string &hex);
  void set_name(const std::string &name);
#ifdef USE_VORK_LITE_WIREGUARD
  void set_wireguard(wireguard::Wireguard *wg);
#endif
  void add_upstream(const std::string &hostport);
  void add_device(const std::string &hex);

  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override;

  ::vorklite::Node &node() { return this->node_; }

 protected:
  ::vorklite::Node node_;
  bool key_bad_{false};
  bool tunneled_{false};
#ifdef USE_VORK_LITE_WIREGUARD
  wireguard::Wireguard *tunnel_{nullptr};
#endif
};

}  // namespace vork_lite
}  // namespace esphome
