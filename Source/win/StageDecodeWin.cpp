// (Windows' own headers first, as PlatformWin.cpp takes them: JUCE's names are written with juce:: in full below)
#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <wincodec.h>

#include "StageDecodeWin.h"

/*  See StageDecodeWin.h. Linked with windowscodecs (CMakeLists.txt, Windows only). */
namespace
{
template <typename T> struct Com
{
    T* p = nullptr;
    Com() = default;
    Com (const Com&) = delete;
    Com& operator= (const Com&) = delete;
    ~Com()                  { if (p != nullptr) p->Release(); }
    T** put()               { if (p != nullptr) { p->Release(); p = nullptr; } return &p; }
    T* operator->() const   { return p; }
    operator T*() const     { return p; }
};

/** COM and a WIC factory for the calling thread, made at its first use and let go when the thread ends. */
struct ThreadWic
{
    ThreadWic()
    {
        const auto hr = CoInitializeEx (nullptr, COINIT_MULTITHREADED);
        started = SUCCEEDED (hr);   // (S_FALSE also: it must be matched. RPC_E_CHANGED_MODE: the thread has COM already, as it is)

        if (FAILED (CoCreateInstance (CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS (factory.put()))))
            factory.p = nullptr;
    }

    ~ThreadWic()
    {
        if (factory.p != nullptr)
        {
            factory.p->Release();
            factory.p = nullptr;
        }

        if (started)
            CoUninitialize();
    }

    bool started = false;
    Com<IWICImagingFactory> factory;
};

IWICImagingFactory* factory()
{
    thread_local ThreadWic wic;
    return wic.factory.p;
}

/** The file's first frame converted to that pixel format. */
bool open (const juce::File& file, const GUID& format, Com<IWICFormatConverter>& out, UINT& w, UINT& h)
{
    auto* f = factory();

    if (f == nullptr || ! file.existsAsFile())
        return false;

    Com<IWICBitmapDecoder> decoder;
    Com<IWICBitmapFrameDecode> frame;

    if (FAILED (f->CreateDecoderFromFilename (file.getFullPathName().toWideCharPointer(), nullptr, GENERIC_READ,
                                              WICDecodeMetadataCacheOnDemand, decoder.put()))
        || FAILED (decoder->GetFrame (0, frame.put()))
        || FAILED (f->CreateFormatConverter (out.put()))
        || FAILED (out->Initialize (frame, format, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))
        || FAILED (out->GetSize (&w, &h)))
        return false;

    return w > 0 && h > 0;
}

struct BandRows final : stage::pixels::Rows
{
    Com<IWICFormatConverter> source;
    int width = 0, height = 0, from = 0, columns = 0, bandTop = -1, bandRows = 0;
    std::vector<juce::uint8> band;

    bool begin (int columnsFrom, int columnsTo, int, int) override
    {
        from = juce::jlimit (0, width, columnsFrom);
        columns = juce::jlimit (0, width - from, columnsTo - columnsFrom);
        bandRows = juce::jmax (1, (1 << 20) / juce::jmax (1, columns * 4));   // (about 1 MB a band)
        band.assign ((size_t) bandRows * (size_t) columns * 4, 0);
        bandTop = -1;
        return columns > 0;
    }

    const juce::uint8* row (int y) override
    {
        if (y < 0 || y >= height || columns <= 0)
            return nullptr;

        if (bandTop < 0 || y < bandTop || y >= bandTop + bandRows)
        {
            const auto rows = juce::jmin (bandRows, height - y);
            const WICRect r { from, y, columns, rows };

            if (FAILED (source->CopyPixels (&r, (UINT) columns * 4, (UINT) ((size_t) rows * (size_t) columns * 4), band.data())))
                return nullptr;

            bandTop = y;
        }

        return band.data() + (size_t) (y - bandTop) * (size_t) columns * 4;
    }
};
}

namespace stage::wic
{
bool decode (const juce::File& file, int channels, Picture& out, bool straight)
{
    const auto& format = channels == 1 ? GUID_WICPixelFormat8bppGray
                       : straight     ? GUID_WICPixelFormat32bppRGBA
                                      : GUID_WICPixelFormat32bppPBGRA;
    Com<IWICFormatConverter> source;
    UINT w = 0, h = 0;

    if (! open (file, format, source, w, h))
        return false;

    out.w = (int) w;
    out.h = (int) h;
    out.channels = channels == 1 ? 1 : 4;
    const auto stride = (UINT) (out.w * out.channels);
    out.data.resize ((size_t) stride * h);
    return SUCCEEDED (source->CopyPixels (nullptr, stride, (UINT) out.data.size(), out.data.data()));
}

std::unique_ptr<pixels::Rows> openRows (const juce::File& file, int& w, int& h)
{
    auto rows = std::make_unique<BandRows>();
    UINT fw = 0, fh = 0;

    if (! open (file, GUID_WICPixelFormat32bppPBGRA, rows->source, fw, fh))
        return {};

    rows->width = w = (int) fw;
    rows->height = h = (int) fh;
    return rows;
}
}
