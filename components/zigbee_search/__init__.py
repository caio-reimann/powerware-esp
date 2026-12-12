import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components.zigbee import ZigbeeComponent
from esphome.const import CONF_DURATION, CONF_ID

DEPENDENCIES = ["zigbee"]

zigbee_search_ns = cg.esphome_ns.namespace("zigbee_search")
ZigbeeSearch = zigbee_search_ns.class_("ZigbeeSearch", cg.Component)

CONF_ZIGBEE_ID = "zigbee_id"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(ZigbeeSearch),
        cv.GenerateID(CONF_ZIGBEE_ID): cv.use_id(ZigbeeComponent),
        cv.Optional(CONF_DURATION, default="30s"): cv.positive_time_period_milliseconds,
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_parent(await cg.get_variable(config[CONF_ZIGBEE_ID])))
    cg.add(var.set_duration(config[CONF_DURATION]))
