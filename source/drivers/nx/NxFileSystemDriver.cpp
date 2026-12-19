/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxFileSystemDriver.cpp
 *
 * Switch storage device enumeration: SD through the "sdmc:" devoptab libnx
 * mounts at startup, USB mass storage through libusbhsfs, and SMB shares
 ***************************************************************************/
#include "NxSwitch.h"
#include <string.h>
#include <stdio.h>
#ifdef NX_USB_STORAGE
#include <usbhsfs.h>
#endif
#include "NxFileSystemDriver.h"

#define NX_SD_PREFIX "sdmc:/"

void NxFileSystemDriver::init()
{
	memset(devices, 0, sizeof(devices));

	// SD: mounted by libnx before main(), never polled
	NxDeviceState & sd = devices[slotSD];
	sd.id = DEVICE_SD;
	CopyString(sd.name, sizeof(sd.name), "SD Card");
	CopyString(sd.stablePrefix, sizeof(sd.stablePrefix), NX_SD_PREFIX);
	CopyString(sd.prefix, sizeof(sd.prefix), NX_SD_PREFIX);
	sd.isPresent = true;
	sd.isMounted = true;

	static const int usbIds[usbSlotCount] = { DEVICE_USB, DEVICE_USB2, DEVICE_USB3 };
	for(int i = 0; i < usbSlotCount; i++)
	{
		NxDeviceState & usb = devices[slotUSB1 + i];
		usb.id = usbIds[i];
		snprintf(usb.name, sizeof(usb.name), "USB Storage %d", i + 1);
		snprintf(usb.stablePrefix, sizeof(usb.stablePrefix), "ums%d:/", i);
		usb.usbInterfaceId = -1;
	}

#ifdef NX_USB_STORAGE
	// Event slot 0: the library signals it on every attach/detach, but we poll instead
	usbReady = R_SUCCEEDED(usbHsFsInitialize(0));
#endif

	smbDriver.init();
	NxDeviceState & smb = devices[slotSMB];
	smb.id = DEVICE_SMB;
	CopyString(smb.name, sizeof(smb.name), "Network Share");
	CopyString(smb.stablePrefix, sizeof(smb.stablePrefix), "smb:/");

	deviceCount = slotCount;
}

void NxFileSystemDriver::shutdown()
{
	smbDriver.shutdown();

#ifdef NX_USB_STORAGE
	if(usbReady)
	{
		usbHsFsExit();
		usbReady = false;
	}
#endif
}

int NxFileSystemDriver::findDeviceIndex(int deviceId) const
{
	for(int i = 0; i < deviceCount; i++)
		if(devices[i].id == deviceId)
			return i;
	return -1;
}

void NxFileSystemDriver::refreshSmbSlot()
{
	NxDeviceState & smb = devices[slotSMB];
	const bool connected = smbDriver.isConnected();
	smb.isPresent = true;
	smb.isMounted = connected;

	if(connected)
		CopyString(smb.prefix, sizeof(smb.prefix), smbDriver.getMountPath());
	else
		smb.prefix[0] = smb.volumeLabel[0] = '\0';
}

int NxFileSystemDriver::enumerateStorageDevices(StorageDevice outDevices[MAX_STORAGE_DEVICES])
{
	refreshSmbSlot();

	int count = 0;
	for(int i = 0; i < deviceCount && count < MAX_STORAGE_DEVICES; i++)
	{
		if(!devices[i].isPresent)
			continue;

		StorageDevice & out = outDevices[count];
		out.id = devices[i].id;
		CopyString(out.name, sizeof(out.name), devices[i].name);
		CopyString(out.volumeLabel, sizeof(out.volumeLabel), devices[i].volumeLabel);
		CopyString(out.prefix, sizeof(out.prefix), (devices[i].id == DEVICE_SMB) ? devices[i].stablePrefix : devices[i].prefix);

		// SD is fixed, SMB needs an explicit connect first. Only USB comes and goes
		const bool fixedDevice = (devices[i].id == DEVICE_SD || devices[i].id == DEVICE_SMB);
		out.removable = !fixedDevice;
		out.autoMountAtStartup = !fixedDevice;
		out.alwaysListed = (devices[i].id == DEVICE_SMB);
		count++;
	}
	return count;
}

bool NxFileSystemDriver::isDevicePresent(int deviceId) const
{
	if(deviceId == DEVICE_SMB)
		return smbDriver.isConnected(); // informational only: SMB is alwaysListed

	const int idx = findDeviceIndex(deviceId);
	return idx >= 0 && devices[idx].isPresent;
}

MountResult NxFileSystemDriver::mountStorageDevice(int deviceId)
{
	const int idx = findDeviceIndex(deviceId);
	if(idx < 0)
		return MountResult::DeviceNotFound; // not ours

	if(deviceId == DEVICE_SMB)
	{
		refreshSmbSlot();
		return smbDriver.isConnected() ? MountResult::Success : MountResult::DeviceNotFound;
	}

	// libusbhsfs mounts a filesystem itself the moment it sees it, so a USB slot is
	// either mounted already (found by the last poll) or there is nothing to mount
	return devices[idx].isMounted ? MountResult::Success : MountResult::DeviceNotFound;
}

const char * NxFileSystemDriver::mountResultMessage(int deviceId, MountResult result)
{
	if(result == MountResult::MountFailed)
		return "Unable to mount device.";

	if(deviceId == DEVICE_SD)
		return "SD card not found!";
	else if(deviceId == DEVICE_USB || deviceId == DEVICE_USB2 || deviceId == DEVICE_USB3)
		return "USB drive not found!";
	else if(deviceId == DEVICE_SMB)
		return "Network share not connected!";

	return "Storage device not found!";
}

void NxFileSystemDriver::invalidateStorageDevice(int deviceId)
{
	if(deviceId == DEVICE_SMB)
	{
		smbDriver.disconnect();
		refreshSmbSlot();
		return;
	}

	const int idx = findDeviceIndex(deviceId);
	if(idx < slotUSB1 || idx > slotUSB3)
		return; // SD never goes away, and anything else is not ours

	// libusbhsfs has no per-device remount (usbHsFsUnmountDevice() stops the drive until it is
	// plugged in again), so the filesystem itself is left alone. The slot is released instead, as
	// on the other platforms: the device list stops showing it at once, and the next poll takes
	// the filesystem back if libusbhsfs still has it mounted. A drive that was just pulled is
	// therefore gone immediately, and one that hiccuped is back within a poll.
	NxDeviceState & slot = devices[idx];
	slot.isMounted = slot.isPresent = false;
	slot.prefix[0] = slot.volumeLabel[0] = '\0';
	slot.usbInterfaceId = -1;
}

void NxFileSystemDriver::pollStorageDevices(int removedIds[MAX_STORAGE_DEVICES], int & outRemovedCount, bool & deviceListChanged)
{
	outRemovedCount = 0;
	deviceListChanged = false;

#ifdef NX_USB_STORAGE
	if(!usbReady)
		return;

	UsbHsFsDevice found[usbSlotCount * 2];
	const u32 foundCount = usbHsFsListMountedDevices(found, sizeof(found) / sizeof(found[0]));

	// Slots whose filesystem is still there keep it, so a slot never changes under the app
	bool claimed[sizeof(found) / sizeof(found[0])] = {};
	for(int i = 0; i < usbSlotCount; i++)
	{
		NxDeviceState & slot = devices[slotUSB1 + i];
		if(!slot.isMounted)
			continue;

		bool stillThere = false;
		for(u32 d = 0; d < foundCount; d++)
		{
			if(!claimed[d] && found[d].usb_if_id == slot.usbInterfaceId && found[d].lun == slot.usbLun && (int)found[d].fs_idx == slot.usbFsIndex)
			{
				claimed[d] = true;
				stillThere = true;
				break;
			}
		}

		if(!stillThere)
		{
			slot.isMounted = slot.isPresent = false;
			slot.prefix[0] = slot.volumeLabel[0] = '\0';
			slot.usbInterfaceId = -1;

			if(outRemovedCount < MAX_STORAGE_DEVICES)
				removedIds[outRemovedCount++] = slot.id;
			deviceListChanged = true;
		}
	}

	// A filesystem seen for the first time takes the first free slot, in attach order
	for(u32 d = 0; d < foundCount; d++)
	{
		if(claimed[d])
			continue;

		for(int i = 0; i < usbSlotCount; i++)
		{
			NxDeviceState & slot = devices[slotUSB1 + i];
			if(slot.isMounted)
				continue;

			slot.isMounted = slot.isPresent = true;
			slot.usbInterfaceId = found[d].usb_if_id;
			slot.usbLun = found[d].lun;
			slot.usbFsIndex = (int)found[d].fs_idx;
			snprintf(slot.prefix, sizeof(slot.prefix), "%s/", found[d].name);
			CopyString(slot.stablePrefix, sizeof(slot.stablePrefix), slot.prefix);
			CopyString(slot.volumeLabel, sizeof(slot.volumeLabel), found[d].product_name);
			deviceListChanged = true;
			break;
		}
	}
#endif
}

const char * NxFileSystemDriver::getDevicePrefix(int device) const
{
	const int idx = findDeviceIndex(device);
	return idx < 0 ? "" : devices[idx].stablePrefix;
}

const char * NxFileSystemDriver::getMountPath(int device) const
{
	if(device == DEVICE_SMB)
		const_cast<NxFileSystemDriver *>(this)->refreshSmbSlot();

	const int idx = findDeviceIndex(device);
	if(idx < 0 || !devices[idx].isMounted || devices[idx].prefix[0] == '\0')
		return "";
	return devices[idx].prefix;
}

const int * NxFileSystemDriver::getValidLoadDevices(int & outCount) const
{
	static const int devices[] = { DEVICE_AUTO, DEVICE_SD, DEVICE_USB, DEVICE_USB2, DEVICE_USB3, DEVICE_SMB };
	outCount = sizeof(devices) / sizeof(devices[0]);
	return devices;
}

const int * NxFileSystemDriver::getValidSaveDevices(int & outCount) const
{
	static const int devices[] = { DEVICE_AUTO, DEVICE_SD, DEVICE_USB, DEVICE_USB2, DEVICE_USB3, DEVICE_SMB };
	outCount = sizeof(devices) / sizeof(devices[0]);
	return devices;
}
