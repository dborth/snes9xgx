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

// mkdir -p
static void MakeFolders(const char * path)
{
	char partial[PATH_MAX];
	if(!CopyPath(partial, sizeof(partial), path))
		return;
	for(char * p = partial + 1; *p; p++)
	{
		if(*p != '/')
			continue;
		*p = '\0';
		mkdir(partial, 0755);
		*p = '/';
	}
	mkdir(partial, 0755);
}

// An XDG base folder, with a trailing '/'. The variable is used if it names a folder under home,
// since the app only reaches files on a storage device; otherwise the standard default is
static bool XdgFolder(char * out, size_t size, const char * variable, const char * home, const char * fallback)
{
	const char * value = getenv(variable);
	const bool usable = value && StartsWith(value, home);
	if(usable ? !CopyPath(out, size, value) : !FormatString(out, size, "%s%s", home, fallback))
		return false;
	EnsureTrailingSlash(out, size);
	return true;
}

// udisks mounts a volume with no label under its UUID: "ABCD-1234" (FAT), 16 hex digits (NTFS) or
// the 36 character form
static bool IsUuid(const char * s)
{
	const size_t len = strlen(s);
	return (len == 9 || len == 16 || len == 36) && strspn(s, "0123456789abcdefABCDEF-") == len
		&& (len != 9 || s[4] == '-');
}

void SdlFileSystemDriver::initXdgFolders()
{
	const char * home = devices[slotHome].path; // ends in '/'
	if(!appFolder || home[0] == '\0')
		return;

	char folder[PATH_MAX];
	if(XdgFolder(dataHome, sizeof(dataHome), "XDG_DATA_HOME", home, ".local/share")
		&& FormatString(folder, sizeof(folder), "%s%s", dataHome, appFolder))
		MakeFolders(folder);

	if(XdgFolder(folder, sizeof(folder), "XDG_CONFIG_HOME", home, ".config")
		&& FormatString(configFolder, sizeof(configFolder), "%s%s", folder, appFolder))
		MakeFolders(configFolder);
}

const char * SdlFileSystemDriver::getBasePath(int device, const char * relative) const
{
	if(device == DEVICE_HOME_DIR && dataHome[0] != '\0' && relative && StartsWith(relative, appFolder))
	{
		const char next = relative[strlen(appFolder)];
		if(next == '\0' || next == '/')
			return dataHome;
	}
	return getMountPath(device);
}

void SdlFileSystemDriver::init()
{
	SdlDeviceState & home = devices[slotHome];
	home.id = DEVICE_HOME_DIR;
	CopyString(home.name, sizeof(home.name), "Home Folder");
	char homePath[PATH_MAX];
	if(CopyPath(homePath, sizeof(homePath), HomeFolder()))
		EnsureTrailingSlash(homePath, sizeof(homePath));
	// A home folder too long to list whole leaves Home out, and the removable drives still work
	if(homePath[0] != '\0' && FitsPrefix(homePath))
	{
		MutexLock guard(lock);
		home.path = home.stablePath = storePath(homePath);
		home.isPresent = true;
		home.isMounted = true;
	}

	initXdgFolders();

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
		name = name ? name + 1 : entry.mnt_dir;
		CopyString(d.label, sizeof(d.label), name);
		d.name[0] = '\0';
		if(!IsUuid(name))
			CopyString(d.name, sizeof(d.name), name);
		d.isCard = StartsWith(entry.mnt_fsname, "/dev/mmcblk");
		count++;
	}
	endmntent(table);
	return count;
}

void SdlFileSystemDriver::releaseSlot(SdlDeviceState & slot)
{
	slot.isMounted = slot.isPresent = false;
	slot.path = "";
	slot.volumeLabel[0] = '\0';
}

int SdlFileSystemDriver::enumerateStorageDevices(StorageDevice outDevices[MAX_STORAGE_DEVICES])
{
	MutexLock guard(lock);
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
		const bool isHome = (devices[i].id == DEVICE_HOME_DIR);
		out.removable = !isHome;
		out.autoMountAtStartup = !isHome;
		out.alwaysListed = false;
		count++;
	}
	return count;
}

bool SdlFileSystemDriver::isDevicePresent(int deviceId) const
{
	MutexLock guard(lock);
	const int idx = findDeviceIndex(deviceId);
	return idx >= 0 && devices[idx].isPresent;
}

// The system has already mounted every drive there is, so a slot is mounted if there is a drive in it
MountResult SdlFileSystemDriver::mountStorageDevice(int deviceId)
{
	MutexLock guard(lock);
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
	MutexLock guard(lock);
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
	const int foundCount = scanDrives(found); // outside the lock: a slow drive must not hold up the menu
	bool claimed[kMaxDrives] = {};
	MutexLock guard(lock);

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
			slot.path = slot.stablePath = storePath(found[d].path);
			CopyString(slot.volumeLabel, sizeof(slot.volumeLabel), found[d].label);
			if(found[d].name[0] != '\0')
				CopyString(slot.name, sizeof(slot.name), found[d].name);
			else if(found[d].isCard)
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
	MutexLock guard(lock);
	const int idx = findDeviceIndex(device);
	return idx < 0 ? "" : devices[idx].stablePath;
}

const char * SdlFileSystemDriver::getMountPath(int device) const
{
	MutexLock guard(lock);
	const int idx = findDeviceIndex(device);
	if(idx < 0 || !devices[idx].isMounted || devices[idx].path[0] == '\0')
		return "";
	return devices[idx].path;
}

const int * SdlFileSystemDriver::getValidLoadDevices(int & outCount) const
{
	static const int devices[] = { DEVICE_AUTO, DEVICE_HOME_DIR, DEVICE_USB, DEVICE_USB2, DEVICE_USB3 };
	outCount = sizeof(devices) / sizeof(devices[0]);
	return devices;
}

const int * SdlFileSystemDriver::getValidSaveDevices(int & outCount) const
{
	static const int devices[] = { DEVICE_AUTO, DEVICE_HOME_DIR, DEVICE_USB, DEVICE_USB2, DEVICE_USB3 };
	outCount = sizeof(devices) / sizeof(devices[0]);
	return devices;
}
