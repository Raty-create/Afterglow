#include "render/PngImage.h"

#define NOMINMAX
#undef APIENTRY
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <cstdint>
#include <limits>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace ag
{
    PngImage DecodePng(const wchar_t* path, int maxDimension)
    {
        if (maxDimension <= 0)
            return {};

        const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE)
            return {};

        const auto load = [&]() -> PngImage
        {
            using Microsoft::WRL::ComPtr;
            ComPtr<IWICImagingFactory> factory;
            ComPtr<IWICBitmapDecoder> decoder;
            ComPtr<IWICBitmapFrameDecode> frame;
            ComPtr<IWICFormatConverter> converter;
            if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                    IID_PPV_ARGS(factory.GetAddressOf())))
                || FAILED(factory->CreateDecoderFromFilename(path, nullptr, GENERIC_READ,
                    WICDecodeMetadataCacheOnDemand, decoder.GetAddressOf()))
                || FAILED(decoder->GetFrame(0, frame.GetAddressOf()))
                || FAILED(factory->CreateFormatConverter(converter.GetAddressOf()))
                || FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
                    WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)))
                return {};

            UINT width = 0, height = 0;
            if (FAILED(converter->GetSize(&width, &height)) || width == 0 || height == 0
                || width > static_cast<UINT>(maxDimension) || height > static_cast<UINT>(maxDimension))
                return {};

            const std::uint64_t byteCount = std::uint64_t{ width } * height * 4;
            if (byteCount > std::numeric_limits<UINT>::max())
                return {};

            PngImage image{ static_cast<int>(width), static_cast<int>(height),
                std::vector<unsigned char>(static_cast<std::size_t>(byteCount)) };
            if (FAILED(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(byteCount), image.pixels.data())))
                return {};

            return image;
        };

        auto image = load();
        if (SUCCEEDED(initialized))
            CoUninitialize();
        return image;
    }
}
