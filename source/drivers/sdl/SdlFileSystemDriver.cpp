/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlFileSystemDriver.cpp
 *
 * Linux storage: the home folder, and removable drives found in the mount table
 ***************************************************************************/
#include <mntent.h>
#include <pwd.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include "SdlFileSystemDriver.h"

// A path that does not fit is never cut short, since a cut-off path names a different folder: the
// copy fails and leaves dst empty (FormatString from safestr.h). Names and labels are only shown,
// so those are cut on a character boundary (CopyString from safestr.h).
static bool CopyPath(char * dst, size_t dstSize, const char * src)
{
	return FormatString(dst, dstSize, "%s", src);
}

// The path of a device is listed in StorageDevice::prefix, which is the smaller buffer. A device
// whose path would not fit there whole cannot be listed, so it is not used at all.
static bool FitsPrefix(const char * path)
{
	return strlen(path) < sizeof(StorageDevice::prefix);
}

static bool StartsWith(const char * s, const char * prefix)
{
	return strncmp(s, prefix, strlen(prefix)) == 0;
}

// Where removable media is mounted by udisks, the desktops and Steam's own SD card handling
static bool IsRemovableMountPoint(const char * dir)
{
	return StartsWith(dir, "/run/media/") || StartsWith(dir, "/media/");
}

// $HOME, falling back to the password database when the environment has none
static const char * HomeFolder()
{
	const char * home = getenv("HOME");
	if(home && home[0] == '/')
		return home;
	const struct passwd * pw = getpwuid(getuid());
	if(pw && pw->pw_dir && pw->pw_dir[0] == '/')
		return pw->pw_dir;
	return "/tmp";
}

static void EnsureTrailingSlash(char * path, size_t size)
{
	const size_t len = strlen(path);
	if(len > 0 && path[len - 1] != '/' && len + 1 < size)
	{
		path[len] = '/';
		path[len + 1] = '\0';
	}
}

void SdlFileSystemDriver::init()
{
	memset(devices, 0, sizeof(devices));

	SdlDeviceState & home = devices[slotHome];
	home.id = DEVICE_SD;
	CopyString(home.name, sizeof(home.name), "Home");
	if(CopyPath(home.path, sizeof(home.path), HomeFolder()))
		EnsureTrailingSlash(home.path, sizeof(home.path));
	// A home folder too long to list whole leaves Home out, and the removable drives still work
	if(home.path[0] != '\0' && FitsPrefix(home.path))
	{
		CopyPath(home.stablePath, sizeof(home.stablePath), home.path);
		home.isPresent = true;
		home.isMounted = true;
	}
	else
	{
		home.path[0] = '\0';
	}

	static const int usbIds[usbSlotCount] = { DEVICE_USB, DEVICE_USB2, DEVICE_USB3 };
	for(int i = 0; i < usbSlotCount; i++)
	{
		SdlDeviceState & usb = devices[slotUSB1 + i];
		usb.id = usbIds[i];
		snprintf(usb.name, sizeof(usb.name), "USB Storage %d", i + 1);
	}

	smbDriver.init();

	// Drives that are already in when the app starts
	int removed[MAX_STORAGE_DEVICES];
	int removedCount = 0;
	bool changed = false;
	pollStorageDevices(removed, removedCount, changed);
}

void SdlFileSystemDriver::shutdown()
{
	smbDriver.shutdown();
}

int SdlFileSystemDriver::findDeviceIndex(int deviceId) const
{
	for(int i = 0; i < slotCount; i++)
		if(devices[i].id == deviceId)
			return i;
	return -1;
}

int SdlFileSystemDriver::scanDrives(Drive drives[kMaxDrives]) const
{
	FILE * table = setmntent("/proc/self/mounts", "r");
	if(!table)
		return 0;

	int count = 0;
	struct mntent entry;
	char buffer[PATH_MAX + 512];
	while(count < kMaxDrives && getmntent_r(table, &entry, buffer, sizeof(buffer)))
	{
		if(!IsRemovableMountPoint(entry.mnt_dir))
			continue;
		// A stale entry for a drive pulled without unmounting stays in the table until the system
		// cleans it up, so the folder itself has to answer
		struct stat st;
		if(stat(entry.mnt_dir, &st) != 0 || !S_ISDIR(st.st_mode))
			continue;

		bool duplicate = false;
		Drive & d = drives[count];
		if(!CopyPath(d.path, sizeof(d.path), entry.mnt_dir))
			continue;
		EnsureTrailingSlash(d.path, sizeof(d.path));
		if(!FitsPrefix(d.path))
			continue;
		for(int i = 0; i < count; i++)
			if(strcmp(drives[i].path, d.path) == 0)
				duplicate = true;
		if(duplicate)
			continue;

		// The label is the mount point's own folder name
		const char * name = strrchr(entry.mnt_dir, '/');
		CopyString(d.label, sizeof(d.label), name ? name + 1 : entry.mnt_dir);
		d.isCard = StartsWith(entry.mnt_fsname, "/dev/mmcblk");
		count++;
	}
	endmntent(table);
	return count;
}

void SdlFileSystemDriver::releaseSlot(SdlDeviceState & slot)
{
	slot.isMounted = slot.isPresent = false;
	slot.path[0] = slot.volumeLabel[0] = '\0';
}

int SdlFileSystemDriver::enumerateStorageDevices(StorageDevice outDevices[MAX_STORAGE_DEVICES])
{
	int count = 0;
	for(int i = 0; i < slotCount && count < MAX_STORAGE_DEVICES; i++)
	{
		if(!devices[i].isPresent)
			continue;
		StorageDevice & out = outDevices[count];
		out.id = devices[i].id;
		CopyString(out.name, sizeof(out.name), devices[i].name);
		CopyString(out.volumeLabel, sizeof(out.volumeLabel), devices[i].volumeLabel);
		CopyPath(out.prefix, sizeof(out.prefix), devices[i].path); // fits: FitsPrefix() was checked when the device was found
		const bool isHome = (devices[i].id == DEVICE_SD);
		out.removable = !isHome;
		out.autoMountAtStartup = !isHome;
		out.alwaysListed = false;
		count++;
	}
	return count;
}

bool SdlFileSystemDriver::isDevicePresent(int deviceId) const
{
	const int idx = findDeviceIndex(deviceId);
	return idx >= 0 && devices[idx].isPresent;
}

// The system has already mounted every drive there is, so a slot is mounted if there is a drive in it
MountResult SdlFileSystemDriver::mountStorageDevice(int deviceId)
{
	const int idx = findDeviceIndex(deviceId);
	if(idx < 0)
		return MountResult::DeviceNotFound; // not ours
	return devices[idx].isMounted ? MountResult::Success : MountResult::DeviceNotFound;
}

const char * SdlFileSystemDriver::mountResultMessage(int deviceId, MountResult result)
{
	if(result == MountResult::MountFailed)
		return "Unable to mount device.";
	if(deviceId == DEVICE_USB || deviceId == DEVICE_USB2 || deviceId == DEVICE_USB3)
		return "Drive not found!";
	if(deviceId == DEVICE_SMB)
		return "Network shares are not available on Linux.";
	return "Storage device not found!";
}

void SdlFileSystemDriver::invalidateStorageDevice(int deviceId)
{
	const int idx = findDeviceIndex(deviceId);
	if(idx < slotUSB1)
		return; // Home never goes away, and anything else is not ours

	// There is no mount to redo, only the system's: release the slot so the device list stops
	// showing the drive at once, and the next poll takes it back if the system still has it
	releaseSlot(devices[idx]);
}

void SdlFileSystemDriver::pollStorageDevices(int removedIds[MAX_STORAGE_DEVICES], int & outRemovedCount, bool & deviceListChanged)
{
	outRemovedCount = 0;
	deviceListChanged = false;

	Drive found[kMaxDrives];
	const int foundCount = scanDrives(found);
	bool claimed[kMaxDrives] = {};

	// Slots whose drive is still there keep it, so a slot never changes under the app
	for(int i = 0; i < usbSlotCount; i++)
	{
		SdlDeviceState & slot = devices[slotUSB1 + i];
		if(!slot.isMounted)
			continue;
		bool stillThere = false;
		for(int d = 0; d < foundCount; d++)
		{
			if(!claimed[d] && strcmp(found[d].path, slot.path) == 0)
			{
				claimed[d] = true;
				stillThere = true;
				break;
			}
		}
		if(!stillThere)
		{
			releaseSlot(slot);
			if(outRemovedCount < MAX_STORAGE_DEVICES)
				removedIds[outRemovedCount++] = slot.id;
			deviceListChanged = true;
		}
	}

	// A drive seen for the first time takes the first free slot, in attach order
	for(int d = 0; d < foundCount; d++)
	{
		if(claimed[d])
			continue;
		for(int i = 0; i < usbSlotCount; i++)
		{
			SdlDeviceState & slot = devices[slotUSB1 + i];
			if(slot.isMounted)
				continue;
			slot.isMounted = slot.isPresent = true;
			CopyPath(slot.path, sizeof(slot.path), found[d].path);
			CopyPath(slot.stablePath, sizeof(slot.stablePath), found[d].path);
			CopyString(slot.volumeLabel, sizeof(slot.volumeLabel), found[d].label);
			if(found[d].isCard)
				CopyString(slot.name, sizeof(slot.name), "SD Card");
			else
				snprintf(slot.name, sizeof(slot.name), "USB Storage %d", i + 1);
			deviceListChanged = true;
			break;
		}
	}
}

const char * SdlFileSystemDriver::getDevicePrefix(int device) const
{
	const int idx = findDeviceIndex(device);
	return idx < 0 ? "" : devices[idx].stablePath;
}

const char * SdlFileSystemDriver::getMountPath(int device) const
{
	const int idx = findDeviceIndex(device);
	if(idx < 0 || !devices[idx].isMounted || devices[idx].path[0] == '\0')
		return "";
	return devices[idx].path;
}

const int * SdlFileSystemDriver::getValidLoadDevices(int & outCount) const
{
	static const int devices[] = { DEVICE_AUTO, DEVICE_SD, DEVICE_USB, DEVICE_USB2, DEVICE_USB3 };
	outCount = sizeof(devices) / sizeof(devices[0]);
	return devices;
}

const int * SdlFileSystemDriver::getValidSaveDevices(int & outCount) const
{
	static const int devices[] = { DEVICE_AUTO, DEVICE_SD, DEVICE_USB, DEVICE_USB2, DEVICE_USB3 };
	outCount = sizeof(devices) / sizeof(devices[0]);
	return devices;
}
