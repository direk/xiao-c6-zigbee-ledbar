import assert from 'node:assert/strict';
import {readFile, writeFile, unlink} from 'node:fs/promises';
import {createHash} from 'node:crypto';
import {prepareDefinition} from '../.tools/z2m-test/node_modules/zigbee-herdsman-converters/dist/index.js';
import {getOtaFirmware, getOtaIndex, parseOtaImage, setOtaConfiguration, Zcl} from '../.tools/z2m-test/node_modules/zigbee-herdsman/dist/index.js';

const root = new URL('../', import.meta.url);
const temporaryConverter = new URL('.tools/z2m-test/xiao-ledbar-under-test.mjs', root);
await writeFile(temporaryConverter, await readFile(new URL('zigbee2mqtt/xiao-ledbar.mjs', root)));
try {
    const {default: source, CONVERTER_VERSION} = await import(temporaryConverter.href);
    const release = JSON.parse(await readFile(new URL('version.json', root)));
    assert.equal(CONVERTER_VERSION, release.version);
    assert(source.description.includes(CONVERTER_VERSION));
    const basicValues = {swBuildId: release.version, dateCode: '20261206', appVersion: 16, hwVersion: 1};
    let saved = false;
    const infoDevice = {
        getEndpoint: (id) => {
            assert.equal(id, 1);
            return {supportsInputCluster: () => true, read: async (cluster, attributes) => {
                assert.equal(cluster, 'genBasic');
                assert.deepEqual(attributes, ['swBuildId', 'dateCode', 'appVersion', 'hwVersion']);
                return basicValues;
            }};
        },
        save: async () => {saved = true;},
    };
    await source.configure(infoDevice);
    assert.equal(infoDevice.softwareBuildID, release.version);
    assert.equal(infoDevice.dateCode, basicValues.dateCode);
    assert.equal(infoDevice.applicationVersion, 16);
    assert(saved);
    let legacySaved = false;
    const legacy = {
        getEndpoint: () => ({supportsInputCluster: () => true, read: async (cluster, attributes) => {
            if (attributes.includes('swBuildId')) throw new Error('UNSUPPORTED_ATTRIBUTE');
            return {appVersion: 3, hwVersion: 1};
        }}),
        save: async () => {legacySaved = true;},
    };
    await source.configure(legacy);
    assert(legacySaved);
    assert.equal(legacy.applicationVersion, 3);
    assert.equal(legacy.softwareBuildID, undefined);
    const definition = prepareDefinition(source);
    assert.equal(definition.ota, true);
    assert.equal(definition.endpoint().default, 1);
    assert.deepEqual(definition.exposes.find(e => e.name === 'antenna').values, ['internal', 'external']);
    assert.deepEqual(definition.exposes.find(e => e.name === 'power_on_behavior').values, ['off', 'on', 'toggle', 'previous']);

    const writes = [];
    const reads = [];
    const endpoint = {
        write: async (...args) => {writes.push(args);},
        read: async (...args) => {reads.push(args);},
        supportsInputCluster: () => true,
    };
    const device = {endpoints: [endpoint]};
    const meta = {mapped: definition, device};
    const antenna = definition.toZigbee.find(c => c.key.includes('antenna'));
    for (const [mode, code] of Object.entries({internal: 0, external: 1})) {
        assert.deepEqual(await antenna.convertSet(endpoint, 'antenna', mode, meta), {state: {antenna: mode}});
        assert.deepEqual(writes.at(-1).slice(0, 2), ['xiaoLedbarSettings', {antenna: code}]);
        const from = definition.fromZigbee.find(c => c.cluster === 'xiaoLedbarSettings');
        assert.deepEqual(from.convert(definition, {data: {antenna: code}}, null, {}, meta), {antenna: mode});
    }
    await assert.rejects(antenna.convertSet(endpoint, 'antenna', 'unknown', meta));
    await antenna.convertGet(endpoint, 'antenna', meta);
    assert.deepEqual(reads.at(-1).slice(0, 2), ['xiaoLedbarSettings', ['antenna']]);
    const power = definition.toZigbee.find(c => c.key.includes('power_on_behavior'));
    for (const [mode, code] of Object.entries({off: 0, on: 1, toggle: 2, previous: 255})) {
        await power.convertSet(endpoint, 'power_on_behavior', mode, meta);
        assert.deepEqual(writes.at(-1).slice(0, 2), ['genOnOff', {startUpOnOff: code}]);
    }

    // Validate custom-cluster registration against the real herdsman schema.
    let customCluster;
    const registration = source.extend[0];
    await registration.configure[0]({addCustomCluster: (name, spec) => {
        customCluster = Zcl.Utils.getCluster(name, undefined, {[name]: spec});
    }});
    assert.equal(customCluster.ID, 0xFC00);
    assert.equal(customCluster.attributes.antenna.ID, 0);
    assert.equal(customCluster.attributes.antenna.type, 0x30);
    console.log('PASS: converter, antenna read/write, custom cluster, power modes, OTA enabled');

    // Exercise the entire prepared configure chain with an outdated endpoint
    // descriptor, rather than only testing the individual extend callbacks.
    class Endpoint {
        ID = 1;
        inputClusters = [0, 3, 4, 5, 6, 8];
        refreshes = 0;
        readRequests = [];
        advertisedSettings = true;
        getInputClusters() {
            return this.inputClusters.map(id => Zcl.Utils.getCluster(id, undefined, cachedDevice.customClusters));
        }
        supportsInputCluster(key) {
            return this.inputClusters.includes(Zcl.Utils.getCluster(key, undefined, cachedDevice.customClusters).ID);
        }
        async updateSimpleDescriptor() {
            this.refreshes++;
            // Model a real ZDO response, not an unconditional converter edit.
            if (this.advertisedSettings) this.inputClusters = [0, 3, 4, 5, 6, 8, 0xFC00];
        }
        async read(cluster, attributes) {
            this.readRequests.push([cluster, attributes]);
            return cluster === 'genBasic' ? basicValues : {antenna: 0};
        }
        async bind() {}
        async configureReporting() {}
    }
    const cachedEndpoint = new Endpoint();
    const cachedDevice = {
        ieeeAddr: '0x0011223344556677',
        powerSource: 'Mains (single phase)',
        endpoints: [cachedEndpoint],
        customClusters: {},
        getEndpoint: id => id === 1 ? cachedEndpoint : undefined,
        addCustomCluster: (name, spec) => {cachedDevice.customClusters[name] = {...spec, name};},
        save: async () => {},
    };
    await definition.configure(cachedDevice, {}, definition);
    assert.equal(cachedEndpoint.refreshes, 1);
    assert(cachedEndpoint.readRequests.some(([cluster, attrs]) => cluster === 'xiaoLedbarSettings' && attrs.includes('antenna')));
    await definition.configure(cachedDevice, {}, definition);
    assert.equal(cachedEndpoint.refreshes, 1, 'Current descriptors should not trigger another ZDO request');
    cachedEndpoint.inputClusters = [0, 3, 4, 5, 6, 8];
    cachedEndpoint.advertisedSettings = false;
    await assert.rejects(definition.configure(cachedDevice, {}, definition), /does not advertise.*0xFC00/);
    assert(!cachedEndpoint.inputClusters.includes(0xFC00), 'Never invent a cluster missing from the actual descriptor');
    console.log('PASS: full configure refreshes stale descriptor and reads antenna; truly missing cluster rejected');

    setOtaConfiguration(new URL('.', root).pathname, undefined);
    const index = await getOtaIndex({url: 'ota/index.json'});
    assert.equal(index.length, 1);
    const entry = index[0];
    const [major, minor, patch] = release.version.split('.').map(Number);
    assert.equal(entry.fileVersion, (major << 24) | (minor << 16) | (patch << 8));
    assert(entry.fileVersion > 3, 'New OTA must upgrade devices running the original v3');
    const data = await getOtaFirmware(entry.url, entry.sha512);
    assert.equal(createHash('sha512').update(data).digest('hex'), entry.sha512);
    const image = parseOtaImage(data);
    assert.equal(image.header.manufacturerCode, entry.manufacturerCode);
    assert.equal(image.header.imageType, entry.imageType);
    assert.equal(image.header.fileVersion, entry.fileVersion);
    assert.equal(image.header.totalImageSize, entry.fileSize);
    assert.equal(image.header.minimumHardwareVersion, 1);
    assert.equal(image.header.maximumHardwareVersion, 1);
    assert.equal(image.elements.length, 1);
    assert.equal(image.elements[0].tagId, 0);
    assert.deepEqual(image.elements[0].data, await readFile(new URL('build/xiao_ledbar.ino.bin', root)));
    const buildHeader = await readFile(new URL('firmware/xiao_ledbar/version.h', root), 'utf8');
    const buildDate = buildHeader.match(/#define LEDBAR_BUILD_DATE "(\d{8})"/)[1];
    for (const text of [release.version, buildDate]) {
        assert(image.elements[0].data.includes(Buffer.concat([Buffer.from([text.length]), Buffer.from(text)])), `Missing Zigbee metadata ${text}`);
    }
    const hosted = JSON.parse(await readFile(new URL('ota/index.github.json', root)))[0];
    assert.equal(hosted.sha512, entry.sha512);
    assert.equal(hosted.url, `https://github.com/direk/xiao-c6-zigbee-ledbar/releases/download/v${release.version}/${entry.fileName}`);
    assert(image.elements[0].data.length <= 0x140000);
    console.log(`PASS: OTA index, checksum, header and payload parsed by herdsman (version ${entry.fileVersion})`);
} finally {
    await unlink(temporaryConverter);
}
