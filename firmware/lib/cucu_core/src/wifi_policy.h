#pragma once
#include <cstdint>

namespace cucu {

// Decide cuándo intentar la red guardada y cuándo abrir el portal.
class WifiPolicy {
 public:
  enum class Action : uint8_t { None, Connect, OpenPortal, ClosePortal };

  static constexpr uint32_t ATTEMPT_MS = 20000;          // entre intentos de conexión
  static constexpr uint32_t BOOT_GRACE_MS = 180000;      // el router tarda más que el ESP32
  static constexpr uint32_t DROP_GRACE_MS = 900000;      // caída con el reloj ya andando
  static constexpr uint32_t NEW_NETWORK_GRACE_MS = 45000;  // clave recién ingresada
  static constexpr uint32_t PORTAL_MS = 180000;
  static constexpr uint32_t PORTAL_MAX_MS = 600000;  // aunque un teléfono siga conectado

  void begin(uint32_t now, bool hasCredentials) { reset(now, hasCredentials, BOOT_GRACE_MS); }
  void credentialsSaved(uint32_t now) { reset(now, true, NEW_NETWORK_GRACE_MS); }
  void credentialsErased(uint32_t now) { reset(now, false, 0); }

  Action update(uint32_t now, bool connected, bool portalInUse) {
    if (portalOpen_) {
      if (portalInUse) portalSince_ = now;  // no cerrarlo mientras alguien escribe la clave
      const bool expired = now - portalSince_ >= PORTAL_MS || now - portalOpened_ >= PORTAL_MAX_MS;
      if (!hasCredentials_ || !expired) return Action::None;
      portalOpen_ = false;
      attempted_ = false;
      offlineSince_ = now;
      grace_ = BOOT_GRACE_MS;
      return Action::ClosePortal;
    }
    if (connected) {
      offlineSince_ = now;
      grace_ = DROP_GRACE_MS;
      attempted_ = false;
      return Action::None;
    }
    if (!hasCredentials_ || now - offlineSince_ >= grace_) {
      portalOpen_ = true;
      portalSince_ = portalOpened_ = now;
      return Action::OpenPortal;
    }
    if (!attempted_ || now - lastAttempt_ >= ATTEMPT_MS) {
      attempted_ = true;
      lastAttempt_ = now;
      return Action::Connect;
    }
    return Action::None;
  }

  bool portalOpen() const { return portalOpen_; }

 private:
  void reset(uint32_t now, bool hasCredentials, uint32_t grace) {
    hasCredentials_ = hasCredentials;
    grace_ = grace;
    offlineSince_ = now;
    attempted_ = false;
    portalOpen_ = false;
  }
  bool hasCredentials_ = false;
  bool attempted_ = false;
  bool portalOpen_ = false;
  uint32_t grace_ = BOOT_GRACE_MS;
  uint32_t offlineSince_ = 0;
  uint32_t lastAttempt_ = 0;
  uint32_t portalSince_ = 0;
  uint32_t portalOpened_ = 0;
};

}  // namespace cucu
