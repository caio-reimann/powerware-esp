import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import number
from esphome.const import DEVICE_CLASS_DURATION, UNIT_SECOND

from . import BcmXcp, bcmxcp_ns

DEPENDENCIES = ["bcmxcp"]

BcmXcpDelayNumber = bcmxcp_ns.class_("BcmXcpDelayNumber", number.Number, cg.Component)

CONF_SHUTDOWN_DELAY = "shutdown_delay"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.use_id(BcmXcp),
        cv.Optional(CONF_SHUTDOWN_DELAY): number.number_schema(
            BcmXcpDelayNumber,
            icon="mdi:timer-outline",
            device_class=DEVICE_CLASS_DURATION,
            unit_of_measurement=UNIT_SECOND,
        ).extend(cv.COMPONENT_SCHEMA),
    }
)


async def to_code(config):
    if CONF_SHUTDOWN_DELAY not in config:
        return
    parent = await cg.get_variable(config["id"])
    var = await number.new_number(
        config[CONF_SHUTDOWN_DELAY], min_value=0, max_value=65534, step=1
    )
    await cg.register_component(var, config[CONF_SHUTDOWN_DELAY])
    cg.add(var.set_parent(parent))
