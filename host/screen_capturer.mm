#include "screen_capturer.h"
#include <QBuffer>
#include <QImage>
#include <QMutexLocker>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <AppKit/AppKit.h>

namespace {

CGFloat currentScaleFactor() {
    CGFloat scale = 2.0;
    if ([NSThread isMainThread]) {
        NSScreen* scr = [NSScreen mainScreen];
        if (scr && scr.backingScaleFactor > 0.0) {
            scale = scr.backingScaleFactor;
        }
    } else {
        __block CGFloat blockScale = 2.0;
        dispatch_sync(dispatch_get_main_queue(), ^{
            NSScreen* scr = [NSScreen mainScreen];
            if (scr && scr.backingScaleFactor > 0.0) {
                blockScale = scr.backingScaleFactor;
            }
        });
        scale = blockScale;
    }
    return scale;
}

} // namespace

@interface LSSStreamOutput : NSObject <SCStreamOutput, SCStreamDelegate>
@property(nonatomic, assign) ScreenCapturer* owner;
@property(nonatomic, assign) int jpegQuality;
@end

@implementation LSSStreamOutput

- (void)stream:(SCStream *)stream
    didOutputSampleBuffer:(CMSampleBufferRef)sampleBuffer
                   ofType:(SCStreamOutputType)type {
    Q_UNUSED(stream);
    if (type != SCStreamOutputTypeScreen || !self.owner || !sampleBuffer) {
        return;
    }
    if (!CMSampleBufferIsValid(sampleBuffer)) {
        return;
    }

    CVPixelBufferRef pixelBuffer = CMSampleBufferGetImageBuffer(sampleBuffer);
    if (!pixelBuffer) {
        return;
    }

    CVPixelBufferLockBaseAddress(pixelBuffer, kCVPixelBufferLock_ReadOnly);
    const size_t width = CVPixelBufferGetWidth(pixelBuffer);
    const size_t height = CVPixelBufferGetHeight(pixelBuffer);
    const size_t bytesPerRow = CVPixelBufferGetBytesPerRow(pixelBuffer);
    const void* baseAddress = CVPixelBufferGetBaseAddress(pixelBuffer);
    const OSType pixelFormat = CVPixelBufferGetPixelFormatType(pixelBuffer);

    if (!baseAddress || width == 0 || height == 0) {
        CVPixelBufferUnlockBaseAddress(pixelBuffer, kCVPixelBufferLock_ReadOnly);
        return;
    }

    QImage::Format qtFormat = QImage::Format_Invalid;
    if (pixelFormat == kCVPixelFormatType_32BGRA || pixelFormat == kCVPixelFormatType_32ARGB) {
        qtFormat = QImage::Format_ARGB32;
    }

    QByteArray encoded;
    if (qtFormat != QImage::Format_Invalid) {
        QImage img(static_cast<const uchar*>(baseAddress),
                   static_cast<int>(width),
                   static_cast<int>(height),
                   static_cast<int>(bytesPerRow),
                   qtFormat);
        QImage copyImg = img.copy();
        CVPixelBufferUnlockBaseAddress(pixelBuffer, kCVPixelBufferLock_ReadOnly);

        QBuffer buf(&encoded);
        buf.open(QIODevice::WriteOnly);
        copyImg.save(&buf, "JPG", qBound(85, self.jpegQuality, 98));
    } else {
        CVPixelBufferUnlockBaseAddress(pixelBuffer, kCVPixelBufferLock_ReadOnly);
    }

    if (!encoded.isEmpty()) {
        self.owner->updateLatestFrame(encoded);
    }
}

- (void)stream:(SCStream *)stream didStopWithError:(NSError *)error {
    Q_UNUSED(stream);
    Q_UNUSED(error);
}

@end

struct ScreenCapturePrivate {
    SCStream* stream = nil;
    LSSStreamOutput* output = nil;
    dispatch_queue_t sampleQueue = nil;
};

ScreenCapturer::ScreenCapturer()
    : m_d(new ScreenCapturePrivate()) {
    m_d->sampleQueue = dispatch_queue_create("com.lanscreensuite.sck.queue", DISPATCH_QUEUE_SERIAL);
}

ScreenCapturer::~ScreenCapturer() {
    stopCapture();
    if (m_d) {
        if (m_d->sampleQueue) {
            dispatch_release(m_d->sampleQueue);
            m_d->sampleQueue = nil;
        }
        delete m_d;
        m_d = nullptr;
    }
}

void ScreenCapturer::updateLatestFrame(const QByteArray& frame) {
    QMutexLocker locker(&m_mutex);
    m_latestFrame = frame;
    m_hasNewFrame = true;
}

QByteArray ScreenCapturer::takeLatestFrame() {
    QMutexLocker locker(&m_mutex);
    if (!m_hasNewFrame || m_latestFrame.isEmpty()) {
        return {};
    }
    m_hasNewFrame = false;
    return m_latestFrame;
}

void ScreenCapturer::stopCapture() {
    if (!m_d || !m_d->stream) {
        return;
    }
    SCStream* oldStream = m_d->stream;
    m_d->stream = nil;
    [oldStream stopCaptureWithCompletionHandler:^(NSError * _Nullable error) {
        Q_UNUSED(error);
    }];
    m_d->output = nil;
}

bool ScreenCapturer::startCaptureMainScreen(int maxPixelWidth, int jpegQuality) {
    if (@available(macOS 12.3, *)) {
        stopCapture();

        const CGFloat scale = currentScaleFactor();

        __block BOOL done = NO;
        __block BOOL success = NO;
        dispatch_semaphore_t sem = dispatch_semaphore_create(0);

        [SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent * _Nullable content, NSError * _Nullable error) {
            if (error || !content || content.displays.count == 0) {
                success = NO;
                done = YES;
                dispatch_semaphore_signal(sem);
                return;
            }

            SCDisplay* mainDisplay = content.displays.firstObject;
            SCContentFilter* filter = [[SCContentFilter alloc] initWithDisplay:mainDisplay excludingWindows:@[]];

            SCStreamConfiguration* config = [[SCStreamConfiguration alloc] init];
            const int pixelW = qMax(640, static_cast<int>(qRound(mainDisplay.width * scale)));
            const int pixelH = qMax(360, static_cast<int>(qRound(mainDisplay.height * scale)));
            int targetW = pixelW;
            int targetH = pixelH;
            if (maxPixelWidth > 0 && pixelW > maxPixelWidth) {
                targetW = maxPixelWidth;
                targetH = static_cast<int>((static_cast<qint64>(pixelH) * targetW) / static_cast<qint64>(pixelW));
            }
            config.width = static_cast<size_t>(targetW);
            config.height = static_cast<size_t>(qMax(360, targetH));
            config.minimumFrameInterval = CMTimeMake(1, 30);
            config.queueDepth = 2;
            config.pixelFormat = kCVPixelFormatType_32BGRA;
            config.showsCursor = YES;

            LSSStreamOutput* out = [[LSSStreamOutput alloc] init];
            out.owner = this;
            out.jpegQuality = jpegQuality;

            SCStream* stream = [[SCStream alloc] initWithFilter:filter configuration:config delegate:out];
            NSError* addErr = nil;
            [stream addStreamOutput:out type:SCStreamOutputTypeScreen sampleHandlerQueue:m_d->sampleQueue error:&addErr];
            if (addErr) {
                success = NO;
                done = YES;
                dispatch_semaphore_signal(sem);
                return;
            }

            m_d->output = out;
            m_d->stream = stream;

            [stream startCaptureWithCompletionHandler:^(NSError * _Nullable startErr) {
                success = (startErr == nil);
                done = YES;
                dispatch_semaphore_signal(sem);
            }];
        }];

        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
        return done && success;
    }
    return false;
}

bool ScreenCapturer::startCaptureWindow(quint32 windowId, int maxPixelWidth, int jpegQuality) {
    if (windowId == 0) {
        return false;
    }
    if (@available(macOS 12.3, *)) {
        stopCapture();

        const CGFloat scale = currentScaleFactor();

        __block BOOL done = NO;
        __block BOOL success = NO;
        dispatch_semaphore_t sem = dispatch_semaphore_create(0);

        [SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent * _Nullable content, NSError * _Nullable error) {
            if (error || !content) {
                success = NO;
                done = YES;
                dispatch_semaphore_signal(sem);
                return;
            }

            SCWindow* targetWin = nil;
            for (SCWindow* w in content.windows) {
                if (w.windowID == static_cast<CGWindowID>(windowId)) {
                    targetWin = w;
                    break;
                }
            }
            if (!targetWin) {
                success = NO;
                done = YES;
                dispatch_semaphore_signal(sem);
                return;
            }

            SCContentFilter* filter = [[SCContentFilter alloc] initWithDesktopIndependentWindow:targetWin];
            SCStreamConfiguration* config = [[SCStreamConfiguration alloc] init];
            const int w = qMax(640, static_cast<int>(qRound(targetWin.frame.size.width * scale)));
            const int h = qMax(360, static_cast<int>(qRound(targetWin.frame.size.height * scale)));
            int outW = w;
            int outH = h;
            if (maxPixelWidth > 0 && outW > maxPixelWidth) {
                outH = static_cast<int>((static_cast<qint64>(h) * maxPixelWidth) / static_cast<qint64>(w));
                outW = maxPixelWidth;
            }
            config.width = static_cast<size_t>(outW);
            config.height = static_cast<size_t>(qMax(360, outH));
            config.minimumFrameInterval = CMTimeMake(1, 30);
            config.queueDepth = 2;
            config.pixelFormat = kCVPixelFormatType_32BGRA;
            config.showsCursor = YES;

            LSSStreamOutput* out = [[LSSStreamOutput alloc] init];
            out.owner = this;
            out.jpegQuality = jpegQuality;

            SCStream* stream = [[SCStream alloc] initWithFilter:filter configuration:config delegate:out];
            NSError* addErr = nil;
            [stream addStreamOutput:out type:SCStreamOutputTypeScreen sampleHandlerQueue:m_d->sampleQueue error:&addErr];
            if (addErr) {
                success = NO;
                done = YES;
                dispatch_semaphore_signal(sem);
                return;
            }

            m_d->output = out;
            m_d->stream = stream;

            [stream startCaptureWithCompletionHandler:^(NSError * _Nullable startErr) {
                success = (startErr == nil);
                done = YES;
                dispatch_semaphore_signal(sem);
            }];
        }];

        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
        return done && success;
    }
    return false;
}