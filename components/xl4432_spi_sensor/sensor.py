"""Arad Dialog 3G water-meter receiver on an XL4432 (Si4432) module.

Port of assafms/Dialog3g-Decoder to ESPHome's native SPI + GPIO API so it
builds on any chip / framework (ESP32-C6 + ESP-IDF included).
"""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.components import binary_sensor, sensor, spi
from esphome.const import (
    DEVICE_CLASS_BATTERY,
    DEVICE_CLASS_PROBLEM,
    DEVICE_CLASS_RUNNING,
    DEVICE_CLASS_WATER,
    STATE_CLASS_TOTAL_INCREASING,
    UNIT_CUBIC_METER,
)

DEPENDENCIES = ["spi"]
AUTO_LOAD = ["binary_sensor"]

CONF_METER_ID = "meter_id"
CONF_IRQ_PIN = "irq_pin"
CONF_PACKET_SNIFF = "packet_sniff"
CONF_ID_AS_SYNC = "id_as_sync"
CONF_FLOWING = "flowing"
CONF_LEAK = "leak"
CONF_BATTERY_LOW = "battery_low"

xl4432_ns = cg.esphome_ns.namespace("xl4432_spi_sensor")
Xl4432SPISensor = xl4432_ns.class_(
    "Xl4432SPISensor", sensor.Sensor, cg.Component, spi.SPIDevice
)


def validate_meter_id(value):
    """Serial number of the meter in hex, e.g. "0xDFC376" (decimal 14664566)."""
    value = cv.string(value).strip().replace(" ", "")
    if value.lower().startswith("0x"):
        value = value[2:]
    if len(value) != 6 or any(c not in "0123456789abcdefABCDEF" for c in value):
        raise cv.Invalid(
            'meter_id must be 6 hex digits (the decimal serial converted to hex), e.g. "0xDFC376"'
        )
    return value.upper()


CONFIG_SCHEMA = (
    sensor.sensor_schema(
        Xl4432SPISensor,
        unit_of_measurement=UNIT_CUBIC_METER,
        accuracy_decimals=3,
        device_class=DEVICE_CLASS_WATER,
        state_class=STATE_CLASS_TOTAL_INCREASING,
    )
    .extend(
        {
            cv.Required(CONF_METER_ID): validate_meter_id,
            cv.Required(CONF_IRQ_PIN): pins.gpio_input_pin_schema,
            cv.Optional(CONF_PACKET_SNIFF, default=False): cv.boolean,
            cv.Optional(CONF_ID_AS_SYNC, default=False): cv.boolean,
            # Water is being drawn right now: the reading grew between the last two packets
            cv.Optional(CONF_FLOWING): binary_sensor.binary_sensor_schema(
                device_class=DEVICE_CLASS_RUNNING
            ),
            # The meter's own leak flag (packet byte 14 bit 2, set by the meter after
            # prolonged continuous flow)
            cv.Optional(CONF_LEAK): binary_sensor.binary_sensor_schema(
                device_class=DEVICE_CLASS_PROBLEM
            ),
            # The meter's own battery flag (packet byte 14 bit 3)
            cv.Optional(CONF_BATTERY_LOW): binary_sensor.binary_sensor_schema(
                device_class=DEVICE_CLASS_BATTERY
            ),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(spi.spi_device_schema(cs_pin_required=True))
)


async def to_code(config):
    var = await sensor.new_sensor(config)
    await cg.register_component(var, config)
    await spi.register_spi_device(var, config)

    irq = await cg.gpio_pin_expression(config[CONF_IRQ_PIN])
    cg.add(var.set_irq_pin(irq))
    cg.add(var.set_meter_id(int(config[CONF_METER_ID], 16)))
    cg.add(var.set_packet_sniff(config[CONF_PACKET_SNIFF]))
    cg.add(var.set_id_as_sync(config[CONF_ID_AS_SYNC]))

    if CONF_FLOWING in config:
        bs = await binary_sensor.new_binary_sensor(config[CONF_FLOWING])
        cg.add(var.set_flowing_sensor(bs))
    if CONF_LEAK in config:
        bs = await binary_sensor.new_binary_sensor(config[CONF_LEAK])
        cg.add(var.set_leak_sensor(bs))
    if CONF_BATTERY_LOW in config:
        bs = await binary_sensor.new_binary_sensor(config[CONF_BATTERY_LOW])
        cg.add(var.set_battery_low_sensor(bs))
