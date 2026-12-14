// Receive-only USB-MIDI driver for the Arduino Due's native USB port.
//
// Builds on Arduino's USBHost library (GPL v2). Written for a Yamaha P-225 but
// works with any class-compliant USB-MIDI device plugged in directly (no hubs).

#pragma once

#include <Arduino.h>
#include <Usb.h>

// The Arduino core calls this on every USB interrupt.
extern "C" void (*gpf_isr)(void);

// USBHost treats a brief dip in the 5V supply as an unplugged device, then waits
// forever for it to be plugged in again. This filter ignores dips while the
// device is still attached and passes everything else on to USBHost.
namespace UsbPowerFilter {
  static void (*libraryIsr)(void) = 0;
  static volatile uint32_t dips = 0;

  static void isr() {
    bool plugEvent = (Is_uhd_disconnection() && Is_uhd_disconnection_int_enabled()) ||
                     (Is_uhd_connection() && Is_uhd_connection_int_enabled());
    bool powerEvent = Is_uhd_vbus_error_interrupt() || Is_otg_vbus_transition();

    if (powerEvent && !plugEvent && UHD_GetVBUSState() == UHD_STATE_CONNECTED) {
      uhd_ack_vbus_error_interrupt();
      otg_ack_vbus_transition();
      dips++;
      return;
    }
    libraryIsr();
  }

  // UHD_Init() puts USBHost's own handler back, so check this regularly.
  static void install() {
    if (gpf_isr == isr || !gpf_isr) return;
    libraryIsr = gpf_isr;
    gpf_isr = isr;
  }
}

class DueUsbMidi : public USBDeviceConfig {
public:
  typedef void (*MessageHandler)(uint8_t status, uint8_t data1, uint8_t data2);

  explicit DueUsbMidi(USBHost &host) : usb(host) {
    resetEndpoints();
    usb.RegisterDeviceClass(this);
  }

  // Call on every loop(). Handles connecting, reconnecting and incoming MIDI.
  void update(MessageHandler onMessage) {
    if (portOff) {
      if (millis() - portOffSince < PORT_OFF_MS) return;
      turnPortOn();
    }
    usb.Task();
    UsbPowerFilter::install();
    retryIfStuck();
    if (connectionLost() || searchedTooLong()) {
      turnPortOff();
      return;
    }
    if (ready) receive(onMessage);
  }

  bool connected() const { return ready; }
  uint32_t powerDips() const { return UsbPowerFilter::dips; }

  // Details of the last connection attempt, for troubleshooting.
  uint16_t vendorId = 0;
  uint16_t productId = 0;
  uint16_t descriptorLength = 0;
  uint32_t lastError = 0;
  uint32_t failedAttempts = 0;
  uint32_t lostConnections = 0; // connections that died without an unplug

  // ---- Called by the USBHost library ----

  virtual uint32_t Init(uint32_t parent, uint32_t port, uint32_t lowspeed) {
    if (address) return USB_ERROR_CLASS_INSTANCE_ALREADY_IN_USE;

    uint32_t error = connect(parent, port, lowspeed);
    lastError = error;
    if (error) {
      failedAttempts++;
      Release();
    }
    return error;
  }

  virtual uint32_t Release() {
    ready = false;
    if (endpoints[IN].hostPipeNum) UHD_Pipe_Free(endpoints[IN].hostPipeNum);
    if (address) usb.GetAddressPool().FreeAddress(address);
    address = 0;
    resetEndpoints();
    return 0;
  }

  virtual uint32_t Poll() { return 0; }
  virtual uint32_t GetAddress() { return address; }

private:
  enum { CONTROL = 0, IN = 1, ENDPOINT_COUNT = 2 };

  static const uint8_t AUDIO_CLASS = 1;
  static const uint8_t MIDI_STREAMING_SUBCLASS = 3;
  static const uint8_t BULK = 2;
  static const uint32_t MAX_PACKET = 64;
  static const uint32_t RETRY_MS = 2000;
  static const uint32_t SEARCH_MS = 3000;
  static const uint32_t PORT_OFF_MS = 500;
  static const uint32_t FRAME_CHECK_MS = 150;

  // Any non-zero value that USBHost doesn't treat specially.
  static const uint32_t ERROR_NO_MIDI = 0xE0;
  static const uint32_t ERROR_NO_PIPE = 0xE1;

  USBHost &usb;
  EpInfo endpoints[ENDPOINT_COUNT];
  uint32_t address = 0;
  uint32_t lastHealthy = 0;
  volatile bool ready = false;

  bool portOff = false;
  uint32_t portOffSince = 0;
  uint32_t searchingSince = 0;
  uint32_t lastFrameCheck = 0;
  uint32_t lastFrame = 0;
  uint32_t stalledChecks = 0;

  // The P-225's descriptor is 303 bytes and its MIDI input endpoint is at byte
  // 289, so a 256-byte buffer is too small.
  uint8_t descriptor[1024];

  void resetEndpoints() {
    for (uint32_t i = 0; i < ENDPOINT_COUNT; i++) {
      endpoints[i].deviceEpNum = 0;
      endpoints[i].hostPipeNum = 0;
      endpoints[i].maxPktSize = (i == CONTROL) ? 8 : 0;
      endpoints[i].epAttribs = 0;
      endpoints[i].bmNakPower = (i == CONTROL) ? USB_NAK_MAX_POWER : USB_NAK_NOWAIT;
    }
  }

  uint32_t connect(uint32_t parent, uint32_t port, uint32_t lowspeed) {
    AddressPool &pool = usb.GetAddressPool();
    UsbDevice *unaddressed = pool.GetUsbDevicePtr(0);
    if (!unaddressed) return USB_ERROR_ADDRESS_NOT_FOUND_IN_POOL;
    if (!unaddressed->epinfo) return USB_ERROR_EPINFO_IS_NULL;

    // A new device answers on address 0 until it is given its own address.
    USB_DEVICE_DESCRIPTOR device;
    EpInfo *original = unaddressed->epinfo;
    unaddressed->epinfo = endpoints;
    unaddressed->lowspeed = lowspeed;
    uint32_t error = usb.getDevDescr(0, 0, sizeof(device), (uint8_t *)&device);
    unaddressed->epinfo = original;
    if (error) return error;

    vendorId = device.idVendor;
    productId = device.idProduct;
    endpoints[CONTROL].maxPktSize = device.bMaxPacketSize0;

    address = pool.AllocAddress(parent, 0, port);
    if (!address) return USB_ERROR_OUT_OF_ADDRESS_SPACE_IN_POOL;
    error = usb.setAddr(0, 0, address);
    if (error) return error;
    delay(5); // USB allows a device 2 ms to switch to its new address

    UsbDevice *assigned = pool.GetUsbDevicePtr(address);
    if (!assigned) return USB_ERROR_ADDRESS_NOT_FOUND_IN_POOL;
    assigned->lowspeed = lowspeed;
    error = usb.setEpInfoEntry(address, 1, endpoints);
    if (error) return error;

    for (uint8_t i = 0; i < device.bNumConfigurations; i++) {
      error = readConfiguration(i);
      if (error) return error;
      if (!findMidiInput()) continue;

      error = usb.setConf(address, 0, descriptor[5]);
      if (error) return error;
      return openInput();
    }
    return ERROR_NO_MIDI;
  }

  uint32_t readConfiguration(uint8_t index) {
    descriptorLength = 0;
    uint32_t error = usb.getConfDescr(address, 0, 9, index, descriptor);
    if (error) return error;

    uint32_t length = descriptor[2] | (descriptor[3] << 8);
    if (length > sizeof(descriptor)) length = sizeof(descriptor);
    error = usb.getConfDescr(address, 0, length, index, descriptor);
    if (!error) descriptorLength = length;
    return error;
  }

  bool findMidiInput() {
    bool inMidiInterface = false;
    uint32_t pos = 0;
    while (pos + 2 <= descriptorLength) {
      const uint8_t *d = descriptor + pos;
      uint8_t length = d[0];
      if (length < 2 || pos + length > descriptorLength) break;

      if (d[1] == USB_DESCRIPTOR_INTERFACE && length >= 9) {
        inMidiInterface = d[5] == AUDIO_CLASS && d[6] == MIDI_STREAMING_SUBCLASS;
      } else if (d[1] == USB_DESCRIPTOR_ENDPOINT && length >= 7 && inMidiInterface) {
        bool isInput = d[2] & 0x80;
        bool isBulk = (d[3] & 0x03) == BULK;
        uint32_t packetSize = d[4] | (d[5] << 8);
        if (isInput && isBulk && packetSize > 0 && packetSize <= MAX_PACKET) {
          endpoints[IN].deviceEpNum = d[2] & 0x0F;
          endpoints[IN].maxPktSize = packetSize;
          return true;
        }
      }
      pos += length;
    }
    return false;
  }

  uint32_t openInput() {
    uint32_t pipe = UHD_Pipe_Alloc(address, endpoints[IN].deviceEpNum,
                                   UOTGHS_HSTPIPCFG_PTYPE_BLK, UOTGHS_HSTPIPCFG_PTOKEN_IN,
                                   endpoints[IN].maxPktSize, 0, UOTGHS_HSTPIPCFG_PBK_1_BANK);
    if (!pipe) return ERROR_NO_PIPE;

    endpoints[IN].hostPipeNum = pipe;
    uint32_t error = usb.setEpInfoEntry(address, ENDPOINT_COUNT, endpoints);
    if (error) return error;

    UHD_Pipe_Send(pipe, tokIN);
    ready = true;
    return 0;
  }

  // The request for data stays open in hardware until a packet arrives. Stopping
  // it between polls, as USBHost::inTransfer() does, could drop a packet that
  // arrives at that moment and leave a light stuck on.
  void receive(MessageHandler onMessage) {
    uint32_t pipe = endpoints[IN].hostPipeNum;
    if (!Is_uhd_pipe_frozen(pipe)) return; // still waiting

    uint8_t packet[MAX_PACKET];
    uint32_t length = 0;
    if (Is_uhd_in_received(pipe)) {
      length = UHD_Pipe_Read(pipe, sizeof(packet), packet);
    }
    UHD_Pipe_Send(pipe, tokIN); // ask for the next packet, also after a bus error

    // USB-MIDI events are 4 bytes: a type code, then the MIDI message.
    for (uint32_t i = 0; i + 4 <= length; i += 4) {
      uint8_t type = packet[i] & 0x0F;
      if (type >= 0x8 && type <= 0xE) {
        onMessage(packet[i + 1], packet[i + 2], packet[i + 3]);
      }
    }
  }

  // USBHost gives up after one failed attempt until the cable is replugged.
  // Reset the device and try again instead.
  void retryIfStuck() {
    uint32_t state = usb.getUsbTaskState();
    bool stuck = !ready && (state == USB_STATE_ERROR || state == USB_STATE_RUNNING);
    if (!stuck) {
      lastHealthy = millis();
    } else if (millis() - lastHealthy > RETRY_MS) {
      lastHealthy = millis();
      usb.setUsbTaskState(USB_ATTACHED_SUBSTATE_RESET_DEVICE);
    }
  }

  // The frame number goes up every millisecond while the USB port is working.
  bool connectionLost() {
    if (!ready) {
      stalledChecks = 0;
      return false;
    }
    if (millis() - lastFrameCheck < FRAME_CHECK_MS) return false;
    lastFrameCheck = millis();

    uint32_t frame = UOTGHS->UOTGHS_HSTFNUM;
    stalledChecks = (frame == lastFrame) ? stalledChecks + 1 : 0;
    lastFrame = frame;
    if (stalledChecks < 2) return false;

    stalledChecks = 0;
    lostConnections++;
    return true;
  }

  // Covers a piano that is plugged in but was missed. Also runs, harmlessly,
  // every few seconds while the piano is off.
  bool searchedTooLong() {
    bool searching = (usb.getUsbTaskState() & USB_STATE_MASK) == USB_STATE_DETACHED;
    if (!searching) searchingSince = millis();
    return millis() - searchingSince > SEARCH_MS;
  }

  // Turning the port's power off and on looks like a replug to the piano.
  void turnPortOff() {
    Release();
    uhd_disable_vbus();
    portOff = true;
    portOffSince = millis();
  }

  void turnPortOn() {
    portOff = false;
    searchingSince = millis();
    otg_disable();
    UHD_Init();
    usb.setUsbTaskState(USB_DETACHED_SUBSTATE_WAIT_FOR_DEVICE);
  }
};
