/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxFileSystemDriver.h
 ***************************************************************************/
#pragma once
#include "../FileSystemDriver.h"
#include "NxSmbDriver.h"

//! State tracker for one storage device slot.
//!\ingroup grp_nx
struct NxDeviceState
{
	int  id;                //!< Device enum value (DEVICE_SD, DEVICE_USB, ...)
	char name[16];          //!< human-readable base name, eg. "SD Card"
	char volumeLabel[16];   //!< best-effort label - empty if none is known
	char prefix[32];        //!< devoptab mount prefix, eg. "ums0:/" - "" whenever isMounted is false
	char stablePrefix[32];  //!< the same string, but never cleared on unmount (the last name this slot had)
	bool isPresent;         //!< found on the last poll
	bool isMounted;         //!< a filesystem is mounted on this slot
	int  usbInterfaceId;    //!< USB slots: libusbhsfs identity of the mounted filesystem (interface, LUN, filesystem index)
	int  usbLun;
	int  usbFsIndex;
};

//! SD: libnx mounts the SD card as "sdmc:" before main() runs, so it is assumed always present.
//!
//! USB: libusbhsfs (a USB mass storage host with FAT and exFAT, plus NTFS and ext in its GPL
//! build) mounts every filesystem it finds under a name like "ums0:". Up to three of them are
//! exposed as USB, USB2 and USB3, in the order they were attached, and a slot is freed when its
//! filesystem goes away. Without NX_USB_STORAGE the USB slots simply never appear.
//!
//! Unlike the Wii U, the mount name is chosen by the library, which gives each filesystem the
//! lowest number not in use, so a USB path saved in one session is not guaranteed to name the
//! same slot in the next. libusbhsfs cannot remount a single drive, so invalidateStorageDevice()
//! releases a USB slot instead and the next poll takes the filesystem back if it is still there.
//!
//! The volume label shown for a USB drive is its product name: libusbhsfs does not report the
//! filesystem's own label.
//!\ingroup grp_nx
class NxFileSystemDriver : public FileSystemDriver
{
	public:
		void init() override;
		void shutdown() override;
		int enumerateStorageDevices(StorageDevice outDevices[MAX_STORAGE_DEVICES]) override;
		MountResult mountStorageDevice(int deviceId) override;
		const char * mountResultMessage(int deviceId, MountResult result) override;
		void invalidateStorageDevice(int deviceId) override;
		void pollStorageDevices(int removedIds[MAX_STORAGE_DEVICES], int & outRemovedCount, bool & deviceListChanged) override;
		bool hasRemovableStorageDevices() const override { return true; }
		bool isDevicePresent(int deviceId) const override;
		const char * getDevicePrefix(int device) const override;
		const char * getMountPath(int device) const override;
		const int * getValidLoadDevices(int & outCount) const override;
		const int * getValidSaveDevices(int & outCount) const override;
		SmbDriver * getSmb() override { return &smbDriver; }

	private:
		static const int slotSD   = 0;
		static const int slotUSB1 = 1;
		static const int slotUSB2 = 2;
		static const int slotUSB3 = 3;
		static const int slotSMB  = 4;
		static const int slotCount = 5;
		static const int usbSlotCount = 3;

		NxDeviceState devices[slotCount];
		int           deviceCount = 0;
		bool          usbReady = false; //!< usbHsFsInitialize() succeeded
		NxSmbDriver   smbDriver;

		int  findDeviceIndex(int deviceId) const;
		void refreshSmbSlot();
};
