import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.const import (
    DEVICE_CLASS_BATTERY,
    DEVICE_CLASS_DURATION,
    DEVICE_CLASS_VOLTAGE,
    ENTITY_CATEGORY_DIAGNOSTIC,
    STATE_CLASS_MEASUREMENT,
    UNIT_PERCENT,
    UNIT_SECOND,
    UNIT_VOLT,
)

from . import BcmXcp

DEPENDENCIES = ["bcmxcp"]

CONF_INPUT_VOLTAGE = "input_voltage"
CONF_OUTPUT_VOLTAGE = "output_voltage"
CONF_LOAD_PERCENT = "load_percent"
CONF_BATTERY_CHARGE = "battery_charge"
CONF_RUNTIME = "runtime"
CONF_NOMINAL_VA = "nominal_va"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.use_id(BcmXcp),
        cv.Optional(CONF_INPUT_VOLTAGE): sensor.sensor_schema(
            unit_of_measurement=UNIT_VOLT,
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_VOLTAGE,
            state_class=STATE_CLASS_MEASUREMENT,
            icon="mdi:transmission-tower",
        ),
        cv.Optional(CONF_OUTPUT_VOLTAGE): sensor.sensor_schema(
            unit_of_measurement=UNIT_VOLT,
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_VOLTAGE,
            state_class=STATE_CLASS_MEASUREMENT,
            icon="mdi:flash",
        ),
        cv.Optional(CONF_LOAD_PERCENT): sensor.sensor_schema(
            unit_of_measurement=UNIT_PERCENT,
            accuracy_decimals=0,
            state_class=STATE_CLASS_MEASUREMENT,
            icon="mdi:gauge",
        ),
        cv.Optional(CONF_BATTERY_CHARGE): sensor.sensor_schema(
            unit_of_measurement=UNIT_PERCENT,
            accuracy_decimals=0,
            device_class=DEVICE_CLASS_BATTERY,
            state_class=STATE_CLASS_MEASUREMENT,
            icon="mdi:battery",
        ),
        cv.Optional(CONF_RUNTIME): sensor.sensor_schema(
            unit_of_measurement=UNIT_SECOND,
            accuracy_decimals=0,
            device_class=DEVICE_CLASS_DURATION,
            state_class=STATE_CLASS_MEASUREMENT,
            icon="mdi:timer-sand",
        ),
        cv.Optional(CONF_NOMINAL_VA): sensor.sensor_schema(
            unit_of_measurement="VA",
            accuracy_decimals=0,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            icon="mdi:sine-wave",
        ),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config["id"])
    for key, setter in (
        (CONF_INPUT_VOLTAGE, "set_input_voltage_sensor"),
        (CONF_OUTPUT_VOLTAGE, "set_output_voltage_sensor"),
        (CONF_LOAD_PERCENT, "set_load_percent_sensor"),
        (CONF_BATTERY_CHARGE, "set_battery_charge_sensor"),
        (CONF_RUNTIME, "set_runtime_sensor"),
        (CONF_NOMINAL_VA, "set_nominal_va_sensor"),
    ):
        if key in config:
            sens = await sensor.new_sensor(config[key])
            cg.add(getattr(parent, setter)(sens))
