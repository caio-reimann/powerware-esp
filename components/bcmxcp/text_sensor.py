import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import text_sensor
from esphome.const import ENTITY_CATEGORY_DIAGNOSTIC

from . import BcmXcp

DEPENDENCIES = ["bcmxcp"]

CONF_MODEL = "model"
CONF_FIRMWARE = "firmware"
CONF_UPS_STATUS = "ups_status"
CONF_ALARMS = "alarms"
CONF_LINK = "link"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.use_id(BcmXcp),
        cv.Optional(CONF_MODEL): text_sensor.text_sensor_schema(icon="mdi:identifier"),
        cv.Optional(CONF_FIRMWARE): text_sensor.text_sensor_schema(
            icon="mdi:chip",
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_UPS_STATUS): text_sensor.text_sensor_schema(icon="mdi:information-outline"),
        cv.Optional(CONF_ALARMS): text_sensor.text_sensor_schema(icon="mdi:alert-outline"),
        cv.Optional(CONF_LINK): text_sensor.text_sensor_schema(
            icon="mdi:serial-port",
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config["id"])
    for key, setter in (
        (CONF_MODEL, "set_model_text"),
        (CONF_FIRMWARE, "set_firmware_text"),
        (CONF_UPS_STATUS, "set_status_text"),
        (CONF_ALARMS, "set_alarms_text"),
        (CONF_LINK, "set_link_text"),
    ):
        if key in config:
            sens = await text_sensor.new_text_sensor(config[key])
            cg.add(getattr(parent, setter)(sens))
