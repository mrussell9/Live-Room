/*  Writes GPU-compressed copies of the pictures inside a live room export's models, so the engine never opens a picture
    out to 4 bytes a pixel (plan 9.6 and 9.11: the trial room's 51 PNG pictures cost 990 MB that way).

        stage_live_compress <export folder> [--block8 <part of a name>[,<part>...]] --maps
        stage_live_compress <export folder> [--block8 <part of a name>[,<part>...]] <model.glb> [<model.glb> ...]

    --maps is for the export as delivered: every picture once, as maps/<name>.png, named by the models; the compressed
    copy is compressed/<name>.ktx. The second form is for a model that carries its pictures inside it.
        stage_live_compress --astc <file.png> <out.astc>

    --block8: pictures whose name holds one of these words (say _orm, or a material's name) are written as ASTC 8 x 8
    (2 bits a pixel) in place of 4 x 4 (8 bits). macOS's encoder offers those two sizes and no 6 x 6.

    For picture n of <model>.glb it writes <export folder>/compressed/<model>.image<n>.ktx: a KTX 1 file holding the picture
    and every smaller size of it down to 1 x 1, each as ASTC 4 x 4 (8 bits a pixel, a quarter of RGBA). The encoder is
    macOS's own (ImageIO, type org.khronos.astc); nothing outside the system is run. Source/StageLive.mm reads these files
    for the room's pictures (Live::Impl::compressedTexture) and falls back to the PNG where there is none.

    --astc writes one picture's full size as a bare .astc file, which sips can turn back into a PNG to see what the
    encoder did to the numbers.

    This is L0's proof. In L1 the step belongs in the export itself (art/live_export.py), which also knows which pictures
    are colour and which are numbers; here the smaller sizes of every picture are averaged the same way.

    Build: clang -fobjc-arc -O2 Tests/stage_live_compress.m -o "$TMPDIR/liveroom-tests/stage_live_compress" \
               -framework Foundation -framework CoreGraphics -framework ImageIO                                          */
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>

/** The picture drawn at a size into plain 8-bit RGB with no colour conversion (the maps' own numbers), as an image. */
static CGImageRef atSize (CGImageRef image, size_t w, size_t h)
{
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate (NULL, w, h, 8, w * 4, space, (CGBitmapInfo) ((uint32_t) kCGBitmapByteOrderDefault | (uint32_t) kCGImageAlphaNoneSkipLast));
    CGColorSpaceRelease (space);
    if (ctx == NULL) return NULL;
    CGContextSetBlendMode (ctx, kCGBlendModeCopy);
    CGContextSetInterpolationQuality (ctx, kCGInterpolationHigh);
    // macOS's ASTC encoder writes the picture's rows bottom row first (found by drawing the trial room: the floor read the
    // empty half of its map). The engine wants the top row first, as it gets from a PNG, so the picture goes in upside down.
    CGContextTranslateCTM (ctx, 0, (CGFloat) h);
    CGContextScaleCTM (ctx, 1, -1);
    CGContextDrawImage (ctx, CGRectMake (0, 0, (CGFloat) w, (CGFloat) h), image);
    CGImageRef made = CGBitmapContextCreateImage (ctx);
    CGContextRelease (ctx);
    return made;
}

/** One size as ASTC blocks of 4 x 4 or 8 x 8, without the .astc file's 16-byte header (or with it, for --astc). */
static NSData* astc (CGImageRef image, BOOL withHeader, int block)
{
    NSMutableData* out = [NSMutableData data];
    CGImageDestinationRef to = CGImageDestinationCreateWithData ((__bridge CFMutableDataRef) out, CFSTR ("org.khronos.astc"), 1, NULL);
    if (to == NULL) return nil;
    NSDictionary* options = nil;
    if (block == 8)
    {
        if (@available (macOS 16, *)) options = @{ (__bridge NSString*) kCGImagePropertyASTCBlockSize: (__bridge NSString*) kCGImagePropertyASTCBlockSize8x8 };
        else { CFRelease (to); return nil; }
    }
    CGImageDestinationAddImage (to, image, (__bridge CFDictionaryRef) options);
    const bool ok = CGImageDestinationFinalize (to);
    CFRelease (to);
    const size_t b4 = (size_t) block, w = CGImageGetWidth (image), h = CGImageGetHeight (image), want = ((w + b4 - 1) / b4) * ((h + b4 - 1) / b4) * 16;
    const uint8_t* b = out.bytes;
    if (! ok || out.length != 16 + want || b[0] != 0x13 || b[1] != 0xAB || b[4] != block || b[5] != block) return nil;      // (not plain blocks of the size asked for: refuse it)
    return withHeader ? out : [out subdataWithRange: NSMakeRange (16, want)];
}

static CGImageRef imageOf (NSData* encoded)
{
    CGImageSourceRef source = CGImageSourceCreateWithData ((__bridge CFDataRef) encoded, NULL);
    if (source == NULL) return NULL;
    CGImageRef image = CGImageSourceCreateImageAtIndex (source, 0, NULL);
    CFRelease (source);
    return image;
}

static NSData* ktxOf (CGImageRef image, int* levelsMade, int block)
{
    const size_t w = CGImageGetWidth (image), h = CGImageGetHeight (image);
    uint32_t levels = 1;
    while ((w >> levels) > 0 || (h >> levels) > 0) ++levels;

    static const uint8_t magic[12] = { 0xAB, 'K', 'T', 'X', ' ', '1', '1', 0xBB, '\r', '\n', 0x1A, '\n' };
    const uint32_t head[13] = { 0x04030201, 0, 1, 0, block == 8 ? 0x93B7u /* RGBA ASTC 8x8 */ : 0x93B0u /* RGBA ASTC 4x4 */, 0x1908 /* RGBA */, (uint32_t) w, (uint32_t) h, 0, 0, 1, levels, 0 };
    NSMutableData* file = [NSMutableData dataWithBytes: magic length: 12];
    [file appendBytes: head length: sizeof (head)];
    for (uint32_t level = 0; level < levels; ++level)
    {
        @autoreleasepool
        {
            const size_t lw = MAX ((size_t) 1, w >> level), lh = MAX ((size_t) 1, h >> level);
            CGImageRef sized = atSize (image, lw, lh);
            NSData* blocks = sized != NULL ? astc (sized, NO, block) : nil;
            if (sized != NULL) CGImageRelease (sized);
            if (blocks == nil) return nil;
            const uint32_t size = (uint32_t) blocks.length;         // (always a multiple of 16: no padding to add)
            [file appendBytes: &size length: 4];
            [file appendData: blocks];
        }
    }
    *levelsMade = (int) levels;
    return file;
}

int main (int argc, const char** argv)
{
    @autoreleasepool
    {
        if (argc == 4 && strcmp (argv[1], "--astc") == 0)
        {
            CGImageRef image = imageOf ([NSData dataWithContentsOfFile: @(argv[2])]);
            CGImageRef plain = image != NULL ? atSize (image, CGImageGetWidth (image), CGImageGetHeight (image)) : NULL;
            NSData* out = plain != NULL ? astc (plain, YES, 4) : nil;
            return out != nil && [out writeToFile: @(argv[3]) atomically: YES] ? 0 : 1;
        }
        if (argc < 3) { fprintf (stderr, "stage_live_compress <export folder> <model.glb> [<model.glb> ...]\n"); return 2; }

        NSString* folder = @(argv[1]);
        NSString* outFolder = [folder stringByAppendingPathComponent: @"compressed"];
        [[NSFileManager defaultManager] createDirectoryAtPath: outFolder withIntermediateDirectories: YES attributes: nil error: nil];
        long long pngBytes = 0, ktxBytes = 0, rgbaBytes = 0;
        int written = 0, failed = 0;
        const CFAbsoluteTime began = CFAbsoluteTimeGetCurrent();

        NSArray* coarse = @[];
        for (int a = 2; a < argc; ++a)
        {
            if (strcmp (argv[a], "--block8") == 0 && a + 1 < argc) { coarse = [@(argv[++a]) componentsSeparatedByString: @","]; continue; }
            if (strcmp (argv[a], "--maps") == 0)
            {
                // the export's own layout: every picture once, as maps/<name>.png, named by the models; the copy is compressed/<name>.ktx
                NSString* maps = [folder stringByAppendingPathComponent: @"maps"];
                for (NSString* file in [[[NSFileManager defaultManager] contentsOfDirectoryAtPath: maps error: nil] sortedArrayUsingSelector: @selector (compare:)])
                {
                    if (! [file.pathExtension.lowercaseString isEqualToString: @"png"] && ! [file.pathExtension.lowercaseString isEqualToString: @"jpg"]) continue;
                    @autoreleasepool
                    {
                        NSData* encoded = [NSData dataWithContentsOfFile: [maps stringByAppendingPathComponent: file]];
                        CGImageRef image = imageOf (encoded);
                        int levels = 0, block = 4;
                        for (NSString* word in coarse) if (word.length > 0 && [file containsString: word]) block = 8;
                        NSData* ktx = image != NULL ? ktxOf (image, &levels, block) : nil;
                        NSString* name = [file.stringByDeletingPathExtension stringByAppendingPathExtension: @"ktx"];
                        if (ktx == nil || ! [ktx writeToFile: [outFolder stringByAppendingPathComponent: name] atomically: YES]) { ++failed; printf ("FAILED  %s\n", name.UTF8String); }
                        else
                        {
                            const size_t w = CGImageGetWidth (image), h = CGImageGetHeight (image);
                            ++written; pngBytes += (long long) encoded.length; ktxBytes += (long long) ktx.length; rgbaBytes += (long long) (w * h * 4 * 4 / 3);
                            printf ("%-44s %5zu x %-5zu %2d sizes  %dx%d  PNG %8.2f MB  compressed %7.2f MB\n", name.UTF8String, w, h, levels, block, block, (double) encoded.length / 1e6, (double) ktx.length / 1e6);
                        }
                        if (image != NULL) CGImageRelease (image);
                    }
                }
                continue;
            }
            NSString* model = @(argv[a]);
            NSData* glb = [NSData dataWithContentsOfFile: [folder stringByAppendingPathComponent: model] options: NSDataReadingMappedIfSafe error: nil];
            const uint8_t* b = glb.bytes;
            uint32_t jsonLength = 0;
            if (glb.length < 20 || memcmp (b, "glTF", 4) != 0) { fprintf (stderr, "%s: not a .glb\n", model.UTF8String); return 1; }
            memcpy (&jsonLength, b + 12, 4);
            NSDictionary* doc = [NSJSONSerialization JSONObjectWithData: [glb subdataWithRange: NSMakeRange (20, jsonLength)] options: 0 error: nil];
            const size_t bin = 20 + (size_t) jsonLength + 8;
            NSArray* images = doc[@"images"];
            NSArray* views = doc[@"bufferViews"];
            for (NSUInteger n = 0; n < images.count; ++n)
            {
                @autoreleasepool
                {
                    NSNumber* view = images[n][@"bufferView"];
                    if (view == nil) { printf ("%s image %lu: kept as a file, not inside the model; skipped\n", model.UTF8String, (unsigned long) n); continue; }
                    const size_t offset = [views[view.unsignedIntegerValue][@"byteOffset"] unsignedLongLongValue], length = [views[view.unsignedIntegerValue][@"byteLength"] unsignedLongLongValue];
                    CGImageRef image = imageOf ([glb subdataWithRange: NSMakeRange (bin + offset, length)]);
                    int levels = 0;
                    int block = 4;
                    for (NSString* word in coarse) if (word.length > 0 && [[images[n][@"name"] description] containsString: word]) block = 8;
                    NSData* ktx = image != NULL ? ktxOf (image, &levels, block) : nil;
                    NSString* name = [NSString stringWithFormat: @"%@.image%lu.ktx", model.stringByDeletingPathExtension, (unsigned long) n];
                    if (ktx == nil || ! [ktx writeToFile: [outFolder stringByAppendingPathComponent: name] atomically: YES])
                    {
                        ++failed;
                        printf ("FAILED  %s (%s)\n", name.UTF8String, [images[n][@"name"] description].UTF8String);
                    }
                    else
                    {
                        const size_t w = CGImageGetWidth (image), h = CGImageGetHeight (image);
                        ++written; pngBytes += (long long) length; ktxBytes += (long long) ktx.length; rgbaBytes += (long long) (w * h * 4 * 4 / 3);
                        printf ("%-28s %5zu x %-5zu %2d sizes  %dx%d  PNG %8.2f MB  compressed %7.2f MB  %s\n", name.UTF8String, w, h, levels, block, block, (double) length / 1e6, (double) ktx.length / 1e6, [images[n][@"name"] description].UTF8String);
                    }
                    if (image != NULL) CGImageRelease (image);
                }
            }
        }
        printf ("%d pictures written, %d failed, in %.0f s: PNG %.1f MB, compressed %.1f MB on disk and on the GPU, against %.1f MB as RGBA with every size\n",
                written, failed, CFAbsoluteTimeGetCurrent() - began, (double) pngBytes / 1e6, (double) ktxBytes / 1e6, (double) rgbaBytes / 1e6);
        return failed == 0 ? 0 : 1;
    }
}
