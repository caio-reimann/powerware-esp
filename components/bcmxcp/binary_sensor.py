import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor
from esphome.const import DEVICE_CLASS_POWER, DEVICE_CLASS_PROBLEM

from . import BcmXcp

DEPENDENCIES = ["bcmxcp"]

CONF_ONLINE = "online"
CONF_ON_BATTERY = "on_battery"
CONF_LOW_BATTERY = "low_battery"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.use_id(BcmXcp),
        cv.Optional(CONF_ONLINE): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_POWER,
            icon="mdi:power-plug",
        ),
        cv.Optional(CONF_ON_BATTERY): binary_sensor.binary_sensor_schema(
            icon="mdi:battery-alert",
        ),
        cv.Optional(CONF_LOW_BATTERY): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_PROBLEM,
            icon="mdi:battery-low",
        ),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config["id"])
    for key, setter in (
        (CONF_ONLINE, "set_online_binary"),
        (CONF_ON_BATTERY, "set_on_battery_binary"),
        (CONF_LOW_BATTERY, "set_low_battery_binary"),
    ):
        if key in config:
            sens = await binary_sensor.new_binary_sensor(config[key])
            cg.add(getattr(parent, setter)(sens))
