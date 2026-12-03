#include <IOKit/IOLib.h>
#include <IOKit/IOMessage.h>
#include <IOKit/IOService.h>
#include <IOKit/pci/IOPCIDevice.h>
#include <IOKit/pci/IOPCIFamilyDefinitions.h>
#include <IOKit/pwr_mgt/IOPM.h>
#include <IOKit/pwr_mgt/RootDomain.h>
#include <architecture/i386/pio.h>
#include <pexpert/pexpert.h>

static IOPMPowerState gPowerStates[2] = {
    { kIOPMPowerStateVersion1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { kIOPMPowerStateVersion1, kIOPMDeviceUsable, kIOPMPowerOn, kIOPMPowerOn, 0, 0, 0, 0, 0, 0, 0, 0 }
};

class AMDSleepFix : public IOService {
    OSDeclareDefaultStructors(AMDSleepFix)

private:
    IOPCIDevice *fXhc0 { nullptr };
    IOPCIDevice *fXhc1 { nullptr };
    IOPCIDevice *fGp17 { nullptr };
    IOPCIDevice *fWifi { nullptr };
    IOService   *fAcpiPci { nullptr };
    IOService   *fAcpiExpert { nullptr };

    IONotifier  *fXhc1Notifier { nullptr };
    IONotifier  *fGp17Notifier { nullptr };
    IONotifier  *fAcpiPciNotifier { nullptr };
    IONotifier  *fAcpiExpertNotifier { nullptr };

    uint16_t fPm1EvtBlk { 0 };
    uint16_t fGpe0Blk   { 0 };
    bool     fHasPm1    { false };
    bool     fHasGpe0   { false };
    bool     fFixEnabled { true };
    bool     fMaskLid    { false };
    uint32_t fSleepCount { 0 };
    uint32_t fXhc1OffCount { 0 };
    uint32_t fGp17OffCount { 0 };
    uint32_t fAcpiPciOffCount { 0 };
    uint32_t fExpertOffCount { 0 };
    uint32_t fWakeCount  { 0 };

    static uint16_t readPmio16(uint8_t reg) {
        outb(0xCD6, reg);
        uint8_t lo = inb(0xCD7);
        outb(0xCD6, static_cast<uint8_t>(reg + 1));
        uint8_t hi = inb(0xCD7);
        return static_cast<uint16_t>(lo | (static_cast<uint16_t>(hi) << 8));
    }

    static bool isValidIoBase(uint16_t base) {
        return (base >= 0x0100 && base < 0xFFF0 && (base & 0x3) == 0);
    }

    static uint8_t getPmCapOffset(IOPCIDevice *dev, uint8_t fallback) {
        if (!dev) return 0;
        OSNumber *num = OSDynamicCast(OSNumber, dev->getProperty("acpi-pmcap-offset"));
        uint32_t off = num ? num->unsigned32BitValue() : fallback;
        if (off >= 0x40 && off <= 0xF8) {
            return static_cast<uint8_t>(off);
        }
        return fallback;
    }

    static uint16_t readPmcsr(IOPCIDevice *dev, uint8_t fallback) {
        if (!dev) return 0xFFFF;
        uint8_t off = getPmCapOffset(dev, fallback);
        if (!off) return 0xFFFF;
        return dev->configRead16(static_cast<uint8_t>(off + 4));
    }

    static uint16_t clearDevicePme(IOPCIDevice *dev, uint8_t fallback) {
        if (!dev) return 0xFFFF;
        uint8_t off = getPmCapOffset(dev, fallback);
        if (!off) return 0xFFFF;
        uint16_t val = dev->configRead16(static_cast<uint8_t>(off + 4));
        if (val == 0xFFFF) return val;
        // Clear PME_En (bit 8) and write-1-to-clear PME_Status (bit 15), preserve D-state bits
        uint16_t next = static_cast<uint16_t>((val & ~0x0100U) | 0x8000U);
        dev->configWrite16(static_cast<uint8_t>(off + 4), next);
        return dev->configRead16(static_cast<uint8_t>(off + 4));
    }

    static IOPCIDevice *findPciDevice(uint16_t wantVendor, uint16_t wantDevice) {
        OSDictionary *matching = IOService::serviceMatching("IOPCIDevice");
        if (!matching) return nullptr;
        OSIterator *iter = IOService::getMatchingServices(matching);
        matching->release();
        if (!iter) return nullptr;

        IOPCIDevice *found = nullptr;
        OSObject *obj = nullptr;
        while ((obj = iter->getNextObject()) != nullptr) {
            IOPCIDevice *dev = OSDynamicCast(IOPCIDevice, obj);
            if (!dev) continue;
            OSData *vd = OSDynamicCast(OSData, dev->getProperty("vendor-id"));
            OSData *dd = OSDynamicCast(OSData, dev->getProperty("device-id"));
            if (!vd || !dd || vd->getLength() < 2 || dd->getLength() < 2) continue;
            uint16_t v = *reinterpret_cast<const uint16_t *>(vd->getBytesNoCopy());
            uint16_t d = *reinterpret_cast<const uint16_t *>(dd->getBytesNoCopy());
            if (v == wantVendor && d == wantDevice) {
                dev->retain();
                found = dev;
                break;
            }
        }
        iter->release();
        return found;
    }

    static IOService *findServiceByClass(const char *className) {
        OSDictionary *matching = IOService::serviceMatching(className);
        if (!matching) return nullptr;
        OSIterator *iter = IOService::getMatchingServices(matching);
        matching->release();
        if (!iter) return nullptr;
        IOService *found = nullptr;
        OSObject *obj = iter->getNextObject();
        if (obj) {
            found = OSDynamicCast(IOService, obj);
            if (found) found->retain();
        }
        iter->release();
        return found;
    }

    void disableS3PmePolicy() {
        if (!fFixEnabled) return;
        const IOOptionBits noPmeS3 = kPCIPMCSPowerStateD3 | kPCIPMCSPMEDisableInS3;
        if (fXhc1) {
            IOReturn r = fXhc1->enablePCIPowerManagement(noPmeS3);
            setProperty("Xhc1DisableS3PmeRet", static_cast<uint32_t>(r), 32);
        }
        if (fXhc0) {
            fXhc0->enablePCIPowerManagement(noPmeS3);
        }
        if (fGp17) {
            fGp17->enablePCIPowerManagement(noPmeS3);
        }
    }

    void resolveDevices() {
        if (!fXhc0) fXhc0 = findPciDevice(0x1022, 0x15e0);
        if (!fXhc1) fXhc1 = findPciDevice(0x1022, 0x15e1);
        if (!fGp17) fGp17 = findPciDevice(0x1022, 0x15db);
        if (!fWifi) fWifi = findPciDevice(0x10ec, 0xc822);
        if (!fAcpiPci) fAcpiPci = findServiceByClass("AppleACPIPCI");
        if (!fAcpiExpert) fAcpiExpert = findServiceByClass("AppleACPIPlatformExpert");

        if (fXhc1 && !fXhc1Notifier) {
            fXhc1Notifier = fXhc1->registerInterest(gIOGeneralInterest, deviceInterestHandler, this, reinterpret_cast<void *>(1));
        }
        if (fGp17 && !fGp17Notifier) {
            fGp17Notifier = fGp17->registerInterest(gIOGeneralInterest, deviceInterestHandler, this, reinterpret_cast<void *>(2));
        }
        if (fAcpiPci && !fAcpiPciNotifier) {
            fAcpiPciNotifier = fAcpiPci->registerInterest(gIOGeneralInterest, deviceInterestHandler, this, reinterpret_cast<void *>(3));
        }
        if (fAcpiExpert && !fAcpiExpertNotifier) {
            fAcpiExpertNotifier = fAcpiExpert->registerInterest(gIOGeneralInterest, deviceInterestHandler, this, reinterpret_cast<void *>(4));
        }
    }

    void applyHardwareFix(bool touchPolicy) {
        if (!fFixEnabled) return;

        if (touchPolicy) {
            disableS3PmePolicy();
        }

        clearDevicePme(fXhc1, 0x50);
        clearDevicePme(fXhc0, 0x50);
        clearDevicePme(fGp17, 0x50);
        clearDevicePme(fWifi, 0x40);

        if (fHasPm1) {
            uint16_t pm1En = inw(static_cast<uint16_t>(fPm1EvtBlk + 2));
            // Bit 14 = PCIEXPWAK_DIS (1 = disable PCIe wake from S3)
            outw(static_cast<uint16_t>(fPm1EvtBlk + 2), static_cast<uint16_t>(pm1En | 0x4000U));
            // Bit 14 = PCIEXPWAK_STS (W1C)
            outw(fPm1EvtBlk, 0x4000U);
        }

        if (fHasGpe0) {
            uint32_t mask = (1U << 25) | (1U << 8);
            if (fMaskLid) mask |= (1U << 14);
            uint32_t gpeEn = inl(static_cast<uint16_t>(fGpe0Blk + 4));
            outl(static_cast<uint16_t>(fGpe0Blk + 4), gpeEn & ~mask);
            outl(fGpe0Blk, mask);
        }
    }

    void snapshot(const char *prefix) {
        char key[64];
        if (fHasPm1) {
            snprintf(key, sizeof(key), "%sPm1Sts", prefix);
            setProperty(key, inw(fPm1EvtBlk), 32);
            snprintf(key, sizeof(key), "%sPm1En", prefix);
            setProperty(key, inw(static_cast<uint16_t>(fPm1EvtBlk + 2)), 32);
        }
        if (fHasGpe0) {
            snprintf(key, sizeof(key), "%sGpe0Sts", prefix);
            setProperty(key, inl(fGpe0Blk), 32);
            snprintf(key, sizeof(key), "%sGpe0En", prefix);
            setProperty(key, inl(static_cast<uint16_t>(fGpe0Blk + 4)), 32);
        }
        snprintf(key, sizeof(key), "%sXhc1Pmcsr", prefix);
        setProperty(key, readPmcsr(fXhc1, 0x50), 32);
        snprintf(key, sizeof(key), "%sXhc0Pmcsr", prefix);
        setProperty(key, readPmcsr(fXhc0, 0x50), 32);
        snprintf(key, sizeof(key), "%sGp17Pmcsr", prefix);
        setProperty(key, readPmcsr(fGp17, 0x50), 32);
    }

    static IOReturn deviceInterestHandler(void *target, void *refCon, UInt32 messageType,
                                          IOService *provider, void *messageArgument, vm_size_t argSize) {
        AMDSleepFix *self = static_cast<AMDSleepFix *>(target);
        if (!self) return kIOReturnSuccess;
        uintptr_t tag = reinterpret_cast<uintptr_t>(refCon);

        if (messageType == kIOMessageDeviceWillPowerOff) {
            if (tag == 1) {
                self->fXhc1OffCount++;
                self->setProperty("Xhc1OffCount", self->fXhc1OffCount, 32);
                self->snapshot("Xhc1OffBefore");
                self->applyHardwareFix(true);
                self->snapshot("Xhc1OffAfter");
            } else if (tag == 2) {
                self->fGp17OffCount++;
                self->setProperty("Gp17OffCount", self->fGp17OffCount, 32);
                self->snapshot("Gp17OffBefore");
                self->applyHardwareFix(false);
                self->snapshot("Gp17OffAfter");
            } else if (tag == 3) {
                self->fAcpiPciOffCount++;
                self->setProperty("AcpiPciOffCount", self->fAcpiPciOffCount, 32);
                self->snapshot("PciOffBefore");
                self->applyHardwareFix(false);
                self->snapshot("PciOffAfter");
            } else if (tag == 4) {
                self->fExpertOffCount++;
                self->setProperty("ExpertOffCount", self->fExpertOffCount, 32);
                self->snapshot("ExpertOffBefore");
                self->applyHardwareFix(false);
                self->snapshot("ExpertOffAfter");
            }
        }
        return kIOReturnSuccess;
    }

public:
    virtual bool start(IOService *provider) APPLE_KEXT_OVERRIDE {
        if (!IOService::start(provider)) return false;

        int dummy = 0;
        if (PE_parse_boot_argn("-amdsleepfixoff", &dummy, sizeof(dummy))) {
            fFixEnabled = false;
        }
        if (PE_parse_boot_argn("-amdsleepfix-lid", &dummy, sizeof(dummy))) {
            fMaskLid = true;
        }

        fPm1EvtBlk = readPmio16(0x60);
        fGpe0Blk   = readPmio16(0x68);
        fHasPm1    = isValidIoBase(fPm1EvtBlk);
        fHasGpe0   = isValidIoBase(fGpe0Blk);

        setProperty("Version", "2.0.0");
        setProperty("FixEnabled", fFixEnabled);
        setProperty("MaskLid", fMaskLid);
        setProperty("Pm1EvtBlk", fPm1EvtBlk, 32);
        setProperty("Gpe0Blk", fGpe0Blk, 32);

        resolveDevices();
        disableS3PmePolicy();
        snapshot("Boot");

        PMinit();
        IOPMrootDomain *root = getPMRootDomain();
        if (root) {
            root->joinPMtree(this);
        }
        registerPowerDriver(this, gPowerStates, 2);

        registerService();
        IOLog("AMDSleepFix 2.0.0: started (PM1=0x%04x GPE0=0x%04x fix=%d)\n",
              fPm1EvtBlk, fGpe0Blk, fFixEnabled ? 1 : 0);
        return true;
    }

    virtual IOReturn setPowerState(unsigned long ordinal, IOService *whatDevice) APPLE_KEXT_OVERRIDE {
        resolveDevices();
        if (ordinal == 0) {
            fSleepCount++;
            setProperty("SleepCount", fSleepCount, 32);
            snapshot("PreSleep");
            applyHardwareFix(true);
            snapshot("AfterFix");
        } else {
            if (fSleepCount > 0) {
                fWakeCount++;
                setProperty("WakeCount", fWakeCount, 32);
                snapshot("Wake");
            }
        }
        return kIOPMAckImplied;
    }

    virtual void stop(IOService *provider) APPLE_KEXT_OVERRIDE {
        if (fXhc1Notifier) { fXhc1Notifier->remove(); fXhc1Notifier = nullptr; }
        if (fGp17Notifier) { fGp17Notifier->remove(); fGp17Notifier = nullptr; }
        if (fAcpiPciNotifier) { fAcpiPciNotifier->remove(); fAcpiPciNotifier = nullptr; }
        if (fAcpiExpertNotifier) { fAcpiExpertNotifier->remove(); fAcpiExpertNotifier = nullptr; }
        PMstop();
        OSSafeReleaseNULL(fXhc0);
        OSSafeReleaseNULL(fXhc1);
        OSSafeReleaseNULL(fGp17);
        OSSafeReleaseNULL(fWifi);
        OSSafeReleaseNULL(fAcpiPci);
        OSSafeReleaseNULL(fAcpiExpert);
        IOService::stop(provider);
    }
};

OSDefineMetaClassAndStructors(AMDSleepFix, IOService)
