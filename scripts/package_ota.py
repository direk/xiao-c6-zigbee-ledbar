#!/usr/bin/env python3
"""Wrap the application binary in Zigbee OTA format (one UpgradeImage element)."""
import hashlib
import json
import re
import struct
import subprocess
import sys
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
from sync_version import metadata

ROOT = Path(__file__).resolve().parents[1]


def make_image(payload, version, manufacturer, image_type, hardware, version_name):
    if not payload or payload[0] != 0xE9:
        raise ValueError("Expected an ESP application binary, not a merged flash image")
    if len(payload) > 0x140000:
        raise ValueError("Application does not fit the xiao-ledbar OTA partition")
    # Header with min/max hardware version, then one standard image subelement.
    header_length = 60
    header = struct.pack(
        '<IHHHHHIH32sIHH',
        0x0BEEF11E, 0x0100, header_length, 0x0004,
        manufacturer, image_type, version, 0x0002,
        f'xiao-ledbar {version_name}'.encode().ljust(32, b'\0'),
        header_length + 6 + len(payload), hardware, hardware,
    )
    return header + struct.pack('<HI', 0x0000, len(payload)) + payload


def main():
    subprocess.run([sys.executable, str(ROOT / 'scripts/sync_version.py'), '--check'], check=True)
    settings, expected_ota, _ = metadata()
    version_name = settings['version']
    source = (ROOT / 'firmware/xiao_ledbar/version.h').read_text()

    def constant(name):
        match = re.search(rf'^#define {name} (0x[0-9A-Fa-f]+|[0-9]+)\s*$', source, re.M)
        if not match:
            raise ValueError(f'Missing integer constant {name}')
        return int(match[1], 0)

    version = constant('LEDBAR_OTA_FILE_VERSION')
    if version != expected_ota:
        raise ValueError('OTA version differs from version.json')
    manufacturer = constant('LEDBAR_OTA_MANUFACTURER')
    image_type = constant('LEDBAR_OTA_IMAGE_TYPE')
    hardware = constant('LEDBAR_OTA_HW_VERSION')
    payload = (ROOT / 'build/xiao_ledbar.ino.bin').read_bytes()
    build_date = re.search(r'^#define LEDBAR_BUILD_DATE "(\d{8})"$', source, re.M)[1]
    for text in (version_name, build_date):
        if bytes([len(text)]) + text.encode() not in payload:
            raise ValueError('Binary metadata differs from release; rebuild firmware before packaging')
    image = make_image(payload, version, manufacturer, image_type, hardware, version_name)
    output = ROOT / 'ota'
    output.mkdir(exist_ok=True)
    filename = f'xiao-ledbar-{version_name}.ota'
    (output / filename).write_bytes(image)
    index = [{
        'fileVersion': version,
        'fileSize': len(image),
        'fileName': filename,
        'manufacturerCode': manufacturer,
        'imageType': image_type,
        'modelId': 'xiao-ledbar',
        'manufacturerName': ['DIY'],
        'hardwareVersionMin': hardware,
        'hardwareVersionMax': hardware,
        'url': f'ota/{filename}',
        'sha512': hashlib.sha512(image).hexdigest(),
    }]
    (output / 'index.json').write_text(json.dumps(index, indent=2) + '\n')
    github_index = [dict(index[0], url=f'https://github.com/direk/xiao-c6-zigbee-ledbar/releases/download/v{version_name}/{filename}')]
    (output / 'index.github.json').write_text(json.dumps(github_index, indent=2) + '\n')
    with ZipFile(output / f'xiao-ledbar-z2m-{version_name}.zip', 'w', ZIP_DEFLATED) as bundle:
        for src, dst in [
            (ROOT / 'zigbee2mqtt/xiao-ledbar.mjs', 'external_converters/xiao-ledbar.mjs'),
            (output / filename, f'ota/{filename}'),
            (output / 'index.json', 'ota/index.json'),
            (output / 'index.github.json', 'ota/index.github.json'),
            (ROOT / 'README.md', 'README.md'),
            (ROOT / 'version.json', 'version.json'),
        ]:
            bundle.write(src, dst)
    print(f'OTA: ota/{filename} ({len(image)} bytes), ota/index.json')


if __name__ == '__main__':
    main()
