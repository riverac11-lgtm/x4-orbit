#pragma once

#include <DownloadTrace.h>

#include <cstdint>
#include <functional>
#include <string>

#ifndef CROSSPOINT_GIT_REPOSITORY
#define CROSSPOINT_GIT_REPOSITORY "jpirnay/witchhunt-reader"
#endif

class ReleaseJsonParser;

class OtaUpdater {
  bool updateAvailable = false;
  std::string latestVersion;
  // The release's title and the opening lines of its notes, for the confirmation dialog. Either
  // may be empty. Under 330 B together, held until the update or Back reboots.
  std::string releaseName;
  std::string releaseNotes;
  std::string otaUrl;
  size_t otaSize = 0;
  // The asset's SHA-256 from the release metadata (GitHub's "digest"), checked against the image
  // before it may boot. Releases from before GitHub listed digests have none.
  uint8_t otaSha256[32] = {};
  bool otaHasSha256 = false;
  size_t processedSize = 0;
  size_t totalSize = 0;
  bool render = false;
  bool cancelRequested = false;

 public:
  enum OtaUpdaterError {
    OK = 0,
    NO_UPDATE,
    HTTP_ERROR,
    JSON_PARSE_ERROR,
    UPDATE_OLDER_ERROR,
    INTERNAL_UPDATE_ERROR,
    OOM_ERROR,
    METADATA_TOO_LARGE_ERROR,
    UPDATE_CANCELLED,
    UPDATE_IN_PROGRESS,
    VALIDATE_FAILED,
    // Release asset was built for another board: chip_id or the embedded board
    // tag disagreed with this build. See FirmwareBoardTag.h.
    WRONG_DEVICE_ERROR,
    // The downloaded image's SHA-256 is not the one the release metadata lists.
    CHECKSUM_ERROR,
    // Wi-Fi is up but names do not resolve: the network has no internet (x4-orbit only).
    NO_INTERNET_ERROR,
  };

  size_t getOtaSize() const { return otaSize; }

  size_t getProcessedSize() const { return processedSize; }

  size_t getTotalSize() const { return totalSize; }

  bool getRender() const { return render; }
  void clearRender() { render = false; }

  bool isUpdateInProgress() const { return otaWriteHandle != nullptr; }

  // Called periodically during the streaming install with (processed, total)
  // so the host can redraw progress and poll for cancel. Return false to abort
  // the install (e.g. Back pressed). Optional; if unset, the install runs to
  // completion without per-chunk UI updates.
  using InstallProgressFn = std::function<bool(size_t processed, size_t total)>;
  void setInstallProgressCallback(InstallProgressFn cb) { installProgressCb = std::move(cb); }

  OtaUpdater() = default;
  bool isUpdateNewer() const;
  const std::string& getLatestVersion() const;
  const std::string& getReleaseName() const { return releaseName; }
  const std::string& getReleaseNotes() const { return releaseNotes; }
  OtaUpdaterError checkForUpdate();
  OtaUpdaterError beginInstallUpdate();
  OtaUpdaterError performInstallUpdateStep();
  void cancelUpdate();
  void cleanupUpdate();
  // Writes what the failed check or install got to (phase, status, TLS error, host, heap) to
  // /.crosspoint/update-log.txt, replacing the last one (UpdateLog.h). True once it is on the card.
  bool saveFailureLog(OtaUpdaterError error) const;

 private:
  static int forceSetOtaBootPartition();
  // Reads one release's metadata and keeps its firmware asset (takeRelease). assetName is the exact
  // asset to accept, or nullptr for x4-orbit's versioned "x4-orbit-v<version>.bin".
  OtaUpdaterError readRelease(const char* url, const char* assetName);
  void takeRelease(const ReleaseJsonParser& release);
  InstallProgressFn installProgressCb;
  // Opaque esp_ota handle for the streaming install (void* avoids including
  // esp_ota_ops.h in the header). Set by beginInstallUpdate, consumed by the step.
  void* otaWriteHandle = nullptr;
  bool installDone = false;
  OtaUpdaterError installResult = OK;
  // What the last transfer reported, for saveFailureLog(): the metadata read or the image download.
  enum class FailureStage : uint8_t { Metadata, Download, AfterDownload };
  FailureStage lastStage = FailureStage::Metadata;
  crosspoint::DownloadTrace lastTrace;
  bool haveTrace = false;
  uint8_t lastAttempts = 0;
  const char* lastRelease = "";  // the release tag of the last metadata read (static storage)
};
