import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import switch

from . import BcmXcp, bcmxcp_ns

DEPENDENCIES = ["bcmxcp"]

UpsAction = bcmxcp_ns.enum("UpsAction")
BcmXcpSwitch = bcmxcp_ns.class_("BcmXcpSwitch", switch.Switch, cg.Component)

CONF_OUTPUT_ON = "output_on"
CONF_OUTPUT_OFF = "output_off"
CONF_OUTPUT_OFF_RETURN = "output_off_return"
CONF_BATTERY_TEST = "battery_test"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.use_id(BcmXcp),
        cv.Optional(CONF_OUTPUT_ON): switch.switch_schema(
            BcmXcpSwitch, icon="mdi:power"
        ).extend(cv.COMPONENT_SCHEMA),
        cv.Optional(CONF_OUTPUT_OFF): switch.switch_schema(
            BcmXcpSwitch, icon="mdi:power-off"
        ).extend(cv.COMPONENT_SCHEMA),
        cv.Optional(CONF_OUTPUT_OFF_RETURN): switch.switch_schema(
            BcmXcpSwitch, icon="mdi:restart"
        ).extend(cv.COMPONENT_SCHEMA),
        cv.Optional(CONF_BATTERY_TEST): switch.switch_schema(
            BcmXcpSwitch, icon="mdi:battery-sync"
        ).extend(cv.COMPONENT_SCHEMA),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config["id"])
    for key, action in (
        (CONF_OUTPUT_ON, UpsAction.OUTPUT_ON),
        (CONF_OUTPUT_OFF, UpsAction.OUTPUT_OFF),
        (CONF_OUTPUT_OFF_RETURN, UpsAction.OUTPUT_OFF_RETURN),
        (CONF_BATTERY_TEST, UpsAction.BATTERY_TEST),
    ):
        if key not in config:
            continue
        var = await switch.new_switch(config[key])
        await cg.register_component(var, config[key])
        cg.add(var.set_parent(parent))
        cg.add(var.set_action(action))
