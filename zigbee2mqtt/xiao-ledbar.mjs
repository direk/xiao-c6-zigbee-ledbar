import {deviceAddCustomCluster, enumLookup, identify, light} from 'zigbee-herdsman-converters/lib/modernExtend';

export default {
    zigbeeModel: ['xiao-ledbar'],
    model: 'xiao-ledbar',
    vendor: 'DIY',
    description: 'XIAO ESP32-C6 dimmable LED strip controller',
    endpoint: () => ({default: 1}),
    extend: [
        deviceAddCustomCluster('xiaoLedbarSettings', {
            ID: 0xFC00,
            attributes: {antenna: {ID: 0x0000, type: 0x30}},
            commands: {},
            commandsResponse: {},
        }),
        light({configureReporting: true, powerOnBehavior: true, effect: false, ota: true}),
        identify(),
        enumLookup({
            name: 'antenna',
            label: 'Antenna',
            lookup: {internal: 0, external: 1},
            cluster: 'xiaoLedbarSettings',
            attribute: 'antenna',
            description: 'RF antenna (default: internal). Connect an external antenna before selecting external. Applied after 1 second; deferred during OTA.',
            entityCategory: 'config',
            reporting: false,
        }),
    ],
};
