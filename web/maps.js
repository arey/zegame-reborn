// SPDX-License-Identifier: GPL-3.0-or-later
//
// Linked into the game and into the map editor: the maps of the player, in the browser.
// They have their own storage, next to the settings. The browser stores a folder as a whole, and
// the game would otherwise erase the maps saved since it was opened. Only the editor writes here.
const MAPS_FOLDER = "/zegame-maps"; // as in GameFiles.cpp

Module["preRun"] = [].concat(Module["preRun"] || [], () => {
    FS.mkdirTree(MAPS_FOLDER);
    const { mount } = FS.mount(IDBFS, {}, MAPS_FOLDER);
    addRunDependency("maps");
    IDBFS.syncfs(mount, true, (error) => {
        if (error) {
            console.error("The maps of the player could not be read:", error);
        }
        removeRunDependency("maps");
    });
    // The files that the page and the editor exchange: [{ name, data }].
    Module["readFolder"] = (folder) => FS.readdir(folder).filter((name) => !name.startsWith("."))
        .map((name) => ({ name, data: FS.readFile(`${folder}/${name}`) }));
    Module["writeFolder"] = (folder, files) => {
        FS.mkdirTree(folder);
        for (const { name } of Module["readFolder"](folder)) {
            FS.unlink(`${folder}/${name}`);
        }
        for (const { name, data } of files) {
            FS.writeFile(`${folder}/${name}`, data);
        }
    };
    // Resolves once the browser has the maps.
    Module["storeMaps"] = () => new Promise((resolve, reject) => {
        IDBFS.syncfs(mount, false, (error) => (error ? reject(error) : resolve()));
    });
});
