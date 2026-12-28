#pragma once
#include <QDir>
#include <QFile>

// Whether this machine has a graphics processor that programs can use.
// Without one, everything including video is decoded and drawn by the CPU.
inline bool hasGpu()
{
    return !QDir("/dev/dri").entryList({"renderD*"}, QDir::System).isEmpty() || QFile::exists("/dev/nvidiactl");
}
