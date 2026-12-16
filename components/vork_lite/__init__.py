"""vØrk Lite: this device as a Lite node of vØrk.

vØrk (https://github.com/vooteleaer/vork) is a serverless network on
WireGuard where devices are addressed by the hash of their key. As a Lite
node, the device links to a full node itself (one found on the local
network by mDNS, else vØrk's public bootstrap node), announces itself by its
own address, and its native API, web server and the rest answer the owner's
devices over vØrk, wherever they are. The protocol is the vork-lite library
(https://github.com/vooteleaer/vork-lite); this is its ESPHome side.

    vork_lite:
      name: headphones         # optional: the name it's announced by

The device makes its own vØrk identity on its first start (kept in flash;
or `key:`, a vØrk key file's 64 bytes in hex, from `vork keygen`) and shows
its link in its log. Pasted into the owner's vØrk dashboard (Devices), the
link's code makes that owner's devices the ones it lets in.
"""

import esphome.codegen as cg
from esphome.components import esp32, wireguard
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_NAME

CODEOWNERS = ["@vooteleaer"]
DEPENDENCIES = ["network"]

vork_lite_ns = cg.esphome_ns.namespace("vork_lite")
VorkLite = vork_lite_ns.class_("VorkLite", cg.Component)

CONF_KEY = "key"
CONF_WIREGUARD_ID = "wireguard_id"
CONF_DEVICES = "devices"
CONF_UPSTREAM = "upstream"
CONF_LIBRARY = "library"

# The vork-lite library this component is made for.
LIBRARY_REPO = "https://github.com/vooteleaer/vork-lite.git"
LIBRARY_REF = "v0.10.0"


def _key(value):
    value = cv.string_strict(value).strip()
    if len(value) != 128 or any(c not in "0123456789abcdefABCDEF" for c in value):
        raise cv.Invalid("a vØrk key: 128 hex digits (a key file's 64 bytes: X25519 secret, then Ed25519 seed)")
    return value.lower()


def _address(value):
    value = cv.string_strict(value).strip().lower()
    if len(value) != 32 or any(c not in "0123456789abcdef" for c in value):
        raise cv.Invalid("a vØrk address: 32 hex digits")
    return value


CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(VorkLite),
            cv.Optional(CONF_WIREGUARD_ID): cv.use_id(wireguard.Wireguard),
            # Full nodes to link to when none is found on the local network
            # (default: vØrk's bootstrap list, in the library).
            cv.Optional(CONF_UPSTREAM, default=[]): cv.ensure_list(cv.string_strict),
            cv.Optional(CONF_KEY): _key,
            cv.Optional(CONF_NAME): cv.string,
            cv.Optional(CONF_DEVICES, default=[]): cv.ensure_list(_address),
            # Another copy of the library: a local folder (`path`), or a git
            # repository and ref. For working on the library itself.
            cv.Optional(CONF_LIBRARY): cv.Schema(
                {
                    cv.Optional("path"): cv.string_strict,
                    cv.Optional("repo"): cv.string_strict,
                    cv.Optional("ref"): cv.string_strict,
                }
            ),
        }
    ).extend(cv.COMPONENT_SCHEMA),
    cv.only_on_esp32,
    cv.only_with_framework("esp-idf"),
)


async def to_code(config):
    lib = config.get(CONF_LIBRARY, {})
    if "path" in lib:
        esp32.add_idf_component(name="vooteleaer/vork-lite", path=lib["path"])
    else:
        esp32.add_idf_component(
            name="vooteleaer/vork-lite",
            repo=lib.get("repo", LIBRARY_REPO),
            ref=lib.get("ref", LIBRARY_REF),
        )

    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    if CONF_KEY in config:
        cg.add(var.set_key(config[CONF_KEY]))
    if CONF_WIREGUARD_ID in config:
        cg.add_define("USE_VORK_LITE_WIREGUARD")
        cg.add(var.set_wireguard(await cg.get_variable(config[CONF_WIREGUARD_ID])))
    for u in config[CONF_UPSTREAM]:
        cg.add(var.add_upstream(u))
    if CONF_NAME in config:
        cg.add(var.set_name(config[CONF_NAME]))
    for d in config[CONF_DEVICES]:
        cg.add(var.add_device(d))
