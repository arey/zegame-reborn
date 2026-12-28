// SPDX-License-Identifier: GPL-3.0-or-later
//
// Just enough of the .zip format for the map editor to exchange maps: writes files without
// compressing them, reads those that Windows, macOS and Linux make.
const crcTable = Uint32Array.from({ length: 256 }, (_, n) => {
    for (let bit = 0; bit < 8; bit++) {
        n = n & 1 ? 0xedb88320 ^ (n >>> 1) : n >>> 1;
    }
    return n;
});

function crc32(bytes) {
    let crc = 0xffffffff;
    for (const byte of bytes) {
        crc = crcTable[(crc ^ byte) & 0xff] ^ (crc >>> 8);
    }
    return (crc ^ 0xffffffff) >>> 0;
}

// files: [{ name, data }], with data as Uint8Array. Returns a Blob.
function writeZip(files) {
    const now = new Date();
    const time = (now.getHours() << 11) | (now.getMinutes() << 5) | (now.getSeconds() >> 1);
    const date = ((now.getFullYear() - 1980) << 9) | ((now.getMonth() + 1) << 5) | now.getDate();
    const parts = [];
    const directory = [];
    let offset = 0;
    let directorySize = 0;
    for (const { name, data } of files) {
        const encodedName = new TextEncoder().encode(name);
        // The part that the header of the file and its entry in the directory share.
        const shared = new DataView(new ArrayBuffer(26));
        shared.setUint16(0, 20, true); // version needed
        shared.setUint16(2, 0x0800, true); // names in UTF-8
        shared.setUint16(6, time, true);
        shared.setUint16(8, date, true);
        shared.setUint32(10, crc32(data), true);
        shared.setUint32(14, data.length, true);
        shared.setUint32(18, data.length, true);
        shared.setUint16(22, encodedName.length, true);
        parts.push(new Uint8Array([0x50, 0x4b, 3, 4]), shared.buffer, encodedName, data);
        const end = new DataView(new ArrayBuffer(14));
        end.setUint32(10, offset, true);
        directory.push(new Uint8Array([0x50, 0x4b, 1, 2, 20, 0]), shared.buffer, end.buffer, encodedName);
        offset += 30 + encodedName.length + data.length;
        directorySize += 46 + encodedName.length;
    }
    const end = new DataView(new ArrayBuffer(22));
    end.setUint32(0, 0x06054b50, true);
    end.setUint16(8, files.length, true);
    end.setUint16(10, files.length, true);
    end.setUint32(12, directorySize, true);
    end.setUint32(16, offset, true);
    return new Blob([...parts, ...directory, end.buffer], { type: "application/zip" });
}

// The files whose name is wanted, without their folders. Throws when the archive is damaged.
async function readZip(bytes, isWanted) {
    const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    let end = bytes.length - 22;
    while (end >= 0 && view.getUint32(end, true) !== 0x06054b50) {
        end--; // a comment may follow
    }
    if (end < 0) {
        throw new Error("not a .zip");
    }
    const files = [];
    let entry = view.getUint32(end + 16, true);
    for (let left = view.getUint16(end + 10, true); left > 0; left--) {
        if (view.getUint32(entry, true) !== 0x02014b50) {
            throw new Error("damaged .zip");
        }
        const method = view.getUint16(entry + 10, true);
        const crc = view.getUint32(entry + 16, true);
        const packedSize = view.getUint32(entry + 20, true);
        const size = view.getUint32(entry + 24, true);
        const nameSize = view.getUint16(entry + 28, true);
        const header = view.getUint32(entry + 42, true);
        const path = new TextDecoder().decode(bytes.subarray(entry + 46, entry + 46 + nameSize));
        entry += 46 + nameSize + view.getUint16(entry + 30, true) + view.getUint16(entry + 32, true);
        const name = path.split(/[\\/]/).pop();
        if (path.startsWith("__MACOSX/") || !isWanted(name, size)) {
            continue;
        }
        const start = header + 30 + view.getUint16(header + 26, true) + view.getUint16(header + 28, true);
        const packed = bytes.subarray(start, start + packedSize);
        let data = packed;
        if (method === 8) {
            const stream = new Blob([packed]).stream().pipeThrough(new DecompressionStream("deflate-raw"));
            data = new Uint8Array(await new Response(stream).arrayBuffer());
        } else if (method !== 0) {
            throw new Error("unknown compression");
        }
        if (data.length !== size || crc32(data) !== crc) {
            throw new Error("damaged .zip");
        }
        files.push({ name, data });
    }
    return files;
}
