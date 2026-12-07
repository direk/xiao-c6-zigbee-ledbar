import {deviceAddCustomCluster, enumLookup, identify, light} from 'zigbee-herdsman-converters/lib/modernExtend';

// Generated from version.json by scripts/sync_version.py. Must match firmware.
export const CONVERTER_VERSION = '1.0.1';

export default {
    zigbeeModel: ['xiao-ledbar'],
    model: 'xiao-ledbar',
    vendor: 'DIY',
    description: `XIAO ESP32-C6 dimmable LED strip controller (firmware/converter ${CONVERTER_VERSION})`,
    configure: async (device) => {
        const endpoint = device.getEndpoint(1);
        // OTA does not necessarily refresh Z2M's cached Simple Descriptor.
        // Query the actual endpoint before modernExtend discovers clusters.
        if (!endpoint.supportsInputCluster(0xFC00)) {
            await endpoint.updateSimpleDescriptor();
            await device.save();
            if (!endpoint.supportsInputCluster(0xFC00)) {
                throw new Error('Endpoint 1 does not advertise settings cluster 0xFC00 after descriptor refresh; check the installed firmware and run Re-interview');
            }
        }
        let values;
        try {
            values = await endpoint.read('genBasic', ['swBuildId', 'dateCode', 'appVersion', 'hwVersion']);
        } catch (error) {
            // The converter must also configure the original v3 long enough
            // to install 1.0.0 through OTA; v3 has no build ID/date attributes.
            if (!String(error.message).includes('UNSUPPORTED_ATTRIBUTE')) throw error;
            values = await endpoint.read('genBasic', ['appVersion', 'hwVersion']);
        }
        for (const [attribute, property] of Object.entries({swBuildId: 'softwareBuildID', dateCode: 'dateCode', appVersion: 'applicationVersion', hwVersion: 'hardwareVersion'})) {
            if (values[attribute] !== undefined) device[property] = values[attribute];
        }
        await device.save();
    },
    endpoint: () => ({default: 1}),
    extend: [
        deviceAddCustomCluster('xiaoLedbarSettings', {
            name: 'xiaoLedbarSettings',
            ID: 0xFC00,
            attributes: {antenna: {name: 'antenna', ID: 0x0000, type: 0x30, read: true, write: true, min: 0, max: 1}},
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
