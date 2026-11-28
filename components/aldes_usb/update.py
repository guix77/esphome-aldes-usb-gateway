"""Expose the native HTTP updater through T.One admission control."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import update
from esphome.components.http_request.update import HttpRequestUpdate
from esphome.components.http_request.ota import OtaHttpRequestComponent
from . import ns, AldesUSB

DEPENDENCIES = ['aldes_usb', 'http_request']
GuardedUpdate = ns.class_('GuardedUpdate', update.UpdateEntity, cg.Component)
CONFIG_SCHEMA = update.update_schema(GuardedUpdate, device_class='firmware').extend({
    cv.Required('aldes_usb_id'): cv.use_id(AldesUSB),
    cv.Required('updater_id'): cv.use_id(HttpRequestUpdate),
    cv.Required('ota_id'): cv.use_id(OtaHttpRequestComponent),
}).extend(cv.COMPONENT_SCHEMA)

async def to_code(config):
    var = await update.new_update(config)
    await cg.register_component(var, config)
    cg.add(var.set_gateway(await cg.get_variable(config['aldes_usb_id'])))
    cg.add(var.set_updater(await cg.get_variable(config['updater_id'])))
    cg.add(var.set_ota(await cg.get_variable(config['ota_id'])))
    cg.add_define('USE_ALDES_USB_WEB_UPDATE')
