// SPDX-License-Identifier: LicenseRef-TICKEY-SDK
#include <cassert>
#include "fakes/Fake.h"
#include "../../src/storage/NandBackend.cpp"
#include "../../src/storage/ExternalFlash.cpp"
int main(int argc, char** argv) {
    assert(argc == 2);
    scenario = argv[1];
    tickey::ExternalFlash storage;
    tickey::ExternalFlash::Info info;
    assert(storage.info(info) == ESP_ERR_INVALID_STATE);
    assert(storage.sync() == ESP_ERR_INVALID_STATE);
    assert(storage.end() == ESP_OK);
    const std::string test = scenario;
    if (test == "existing" || test == "sync-error" || test == "geometry")
        fatExists = true;
    if (test == "corrupt")
        flags["formatted"] = 1;
    if (test == "geometry")
        block.geometry.read_size = block.geometry.write_size = 8192;
    tickey::ExternalFlash::Options options;
    options.formatIfEmpty = test == "fresh" || test == "corrupt" || test == "io-error" ||
                            test == "nvs-read-error" || test == "nvs-write-error" ||
                            test == "format-error" || test == "format-sync-error" ||
                            test == "floating-miso";
    auto result = storage.begin(options);
    if (test == "absent" || test == "absent-zero") {
        assert(result == ESP_ERR_NOT_FOUND && formats == 0 && releases == 0 && frees == 1);
    } else if (test == "floating-miso" || test == "pull-read-error" || test == "pull-restore-error") {
        assert(probes == 2 && nandProbes == 0 && formats == 0 && frees == 1 && !storage.mounted());
        if (test == "pull-restore-error") {
            assert(result == ESP_ERR_INVALID_STATE && misoPull == GPIO_PULLDOWN_ONLY);
        } else {
            assert(misoPull == GPIO_PULLUP_ONLY);
            assert(result == (test == "floating-miso" ? ESP_ERR_NOT_FOUND : ESP_FAIL));
        }
    } else if (test == "fresh" || test == "existing" || test == "sync-error") {
        assert(result == ESP_OK && storage.mounted());
        assert(storage.begin() == ESP_OK && probes == 1);
        assert(storage.info(info) == ESP_OK && info.capacityBytes == 120ull * 1024 * 1024 &&
               info.sectorBytes == 2048);
        assert(std::string(storage.basePath()) == "/galleryfs");
        assert(formats == (test == "fresh" ? 1 : 0));
        BYTE data[4096]{};
        assert(diskRead(0, data, 3, 1) == RES_OK && ioAddress == 6144 && ioSize == 2048);
        assert(diskWrite(0, data, 3, 1) == RES_OK && ioAddress == 6144);
        assert(diskRead(0, nullptr, 0, 1) == RES_PARERR);
        assert(diskWrite(0, data, UINT32_MAX, 1) == RES_PARERR);
        assert(diskRead(0, data, 61439, 2) == RES_PARERR);
        assert(diskRead(0, data, 0, 0) == RES_PARERR);
        if (test == "sync-error") {
            assert(storage.end() == ESP_FAIL && storage.mounted() && frees == 0);
            scenario = "existing";
        }
        assert(storage.end() == ESP_OK && !storage.mounted() && frees == 1 && releases == 1);
        assert(storage.end() == ESP_OK && releases == 1);
    } else if (test == "format-error" || test == "format-sync-error") {
        assert(result != ESP_OK && !storage.mounted() && formats == 1 && frees == 1);
        assert(flags["formatted"] == 1);
        scenario = "corrupt";
        fatExists = false;
        assert(storage.begin(options) == ESP_ERR_INVALID_STATE && formats == 1);
    } else {
        assert(result != ESP_OK && !storage.mounted() && formats == 0 && frees == 1);
        if (test == "blank")
            assert(flags.empty()); // Default mount never provisions.
        if (test == "corrupt")
            assert(result == ESP_ERR_INVALID_STATE);
        if (test == "geometry")
            assert(result == ESP_ERR_NOT_SUPPORTED);
        if (test == "unknown-chip")
            assert(result == ESP_ERR_NOT_SUPPORTED);
        if (test == "driven-tail-ff") {
            assert(result == ESP_ERR_INVALID_RESPONSE && probes == 2 && nandProbes == 1);
            assert(misoPull == GPIO_PULLUP_ONLY);
        }
    }
    // Every error path must release the bus so an application can retry.
    scenario = "existing";
    fatExists = true;
    block.geometry.read_size = block.geometry.write_size = 2048;
    assert(storage.begin() == ESP_OK);
    assert(storage.end() == ESP_OK);
}
