const folders = ['/data/local/tmp/hyperviper-menu', '/data/data/com.AnotherAxiom.GorillaTag/code_cache/hyperviper-menu'];
let loaded = false;
for (const folder of folders) {
    if (loaded) break;
    try {
        Module.load(folder + '/libhyperviper-menu.so');
        loaded = true;
        console.log('Loaded from ' + folder);
    } catch (e) {
        console.log("Couldn't load from " + folder + ': ' + e.message);
    }
}
