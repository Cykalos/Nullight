#pragma once
#include "core.h"
#include <string>

namespace nl {
// Loads a PNG, JPEG, BMP, GIF, TIFF or JPEG XR picture through Windows Imaging
// Component. Large pictures are reduced to at most 1920 pixels wide (aspect kept),
// which is more than the capture zones need. Throws a readable message on error.
ReferenceImage loadReferenceImage(const std::wstring& path);
}
