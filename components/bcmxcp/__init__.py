import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import uart
from esphome.const import CONF_ID, CONF_UPDATE_INTERVAL

DEPENDENCIES = ["uart"]
CODEOWNERS = []

bcmxcp_ns = cg.esphome_ns.namespace("bcmxcp")
BcmXcp = bcmxcp_ns.class_("BcmXcp", cg.PollingComponent, uart.UARTDevice)

def _min_interval(config):
    interval = config[CONF_UPDATE_INTERVAL]
    # ESPHome 2026 stores the period as an object whose total_seconds is a
    # number, not a method. An int here is already milliseconds.
    seconds = interval / 1000.0 if isinstance(interval, int) else interval.total_seconds
    if seconds < 15:
        raise cv.Invalid(
            "The minimum interval is 15s. The 9120 may take up to 2s to answer, "
            "and each poll requests three XCP blocks."
        )
    return config


CONFIG_SCHEMA = cv.All(
    cv.Schema({cv.GenerateID(): cv.declare_id(BcmXcp)})
    .extend(cv.polling_component_schema("30s"))
    .extend(uart.UART_DEVICE_SCHEMA),
    _min_interval,
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
