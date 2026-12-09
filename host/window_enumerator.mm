#include "window_enumerator.h"
#include <CoreGraphics/CoreGraphics.h>
#include <CoreFoundation/CoreFoundation.h>

namespace {

QString cfStringToQString(CFStringRef str) {
    if (!str) {
        return {};
    }
    const CFIndex length = CFStringGetLength(str);
    if (length <= 0) {
        return {};
    }
    const CFIndex maxSize = CFStringGetMaximumSizeForEncoding(length, kCFStringEncodingUTF8) + 1;
    QByteArray utf8(static_cast<int>(maxSize), '\0');
    if (!CFStringGetCString(str, utf8.data(), maxSize, kCFStringEncodingUTF8)) {
        return {};
    }
    return QString::fromUtf8(utf8.constData());
}

int cfNumberToInt(CFNumberRef num) {
    int value = 0;
    if (num && CFNumberGetValue(num, kCFNumberIntType, &value)) {
        return value;
    }
    return 0;
}

} // namespace

QVector<WindowInfo> enumerateMacWindows() {
    QVector<WindowInfo> result;

    const CGWindowListOption options =
        kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements;
    CFArrayRef windowList = CGWindowListCopyWindowInfo(options, kCGNullWindowID);
    if (!windowList) {
        return result;
    }

    const CFIndex count = CFArrayGetCount(windowList);
    for (CFIndex i = 0; i < count; ++i) {
        CFDictionaryRef dict = static_cast<CFDictionaryRef>(CFArrayGetValueAtIndex(windowList, i));
        if (!dict) {
            continue;
        }

        CFNumberRef layerRef = static_cast<CFNumberRef>(CFDictionaryGetValue(dict, kCGWindowLayer));
        const int layer = cfNumberToInt(layerRef);
        if (layer != 0) {
            continue;
        }

        CFNumberRef winIdRef = static_cast<CFNumberRef>(CFDictionaryGetValue(dict, kCGWindowNumber));
        const int winId = cfNumberToInt(winIdRef);
        if (winId <= 0) {
            continue;
        }

        CFStringRef ownerRef = static_cast<CFStringRef>(CFDictionaryGetValue(dict, kCGWindowOwnerName));
        CFStringRef nameRef = static_cast<CFStringRef>(CFDictionaryGetValue(dict, kCGWindowName));

        const QString ownerName = cfStringToQString(ownerRef).trimmed();
        const QString title = cfStringToQString(nameRef).trimmed();

        if (ownerName.isEmpty() && title.isEmpty()) {
            continue;
        }

        WindowInfo info;
        info.windowId = static_cast<quint32>(winId);
        info.ownerName = ownerName.isEmpty() ? QStringLiteral("未知应用") : ownerName;
        info.title = title.isEmpty() ? QStringLiteral("无标题窗口") : title;
        result.append(info);
    }

    CFRelease(windowList);
    return result;
}