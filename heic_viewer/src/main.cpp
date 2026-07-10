#include <wx/wx.h>
#include <wx/filename.h>
#include <wx/scrolwin.h>

#include <cstdio>
#include <dlfcn.h>
#include <fcntl.h>

#include <unistd.h>

#include <memory>
#include <string>

namespace {

struct heif_context;
struct heif_image_handle;
struct heif_image;
struct heif_reading_options;

enum heif_error_code {
    heif_error_Ok = 0,
};

struct heif_error {
    heif_error_code code;
    int subcode;
    const char* message;
};

enum heif_colorspace {
    heif_colorspace_undefined = 99,
    heif_colorspace_RGB = 1,
};

enum heif_chroma {
    heif_chroma_undefined = 99,
    heif_chroma_planar = 0,
    heif_chroma_interleaved_RGB = 10,
    heif_chroma_interleaved_RGBA = 11,
};

enum heif_channel {
    heif_channel_interleaved = 10,
};

using HeifInitFn = heif_error (*)(const char*);
using HeifDeinitFn = void (*)();
using HeifContextAllocFn = heif_context* (*)();
using HeifContextFreeFn = void (*)(heif_context*);
using HeifContextReadFromFileFn = heif_error (*)(heif_context*, const char*, const heif_reading_options*);
using HeifContextGetPrimaryImageHandleFn = heif_error (*)(const heif_context*, heif_image_handle**);
using HeifContextGetNumberOfTopLevelImagesFn = int (*)(heif_context*);
using HeifContextGetListOfTopLevelImageIDsFn = int (*)(heif_context*, int*, int);
using HeifContextGetImageHandleFn = heif_error (*)(heif_context*, int, heif_image_handle**);
using HeifImageHandleReleaseFn = void (*)(const heif_image_handle*);
using HeifImageHandleGetWidthFn = int (*)(const heif_image_handle*);
using HeifImageHandleGetHeightFn = int (*)(const heif_image_handle*);
using HeifDecodeImageFn = heif_error (*)(const heif_image_handle*, heif_image**, heif_colorspace, heif_chroma, const void*);
using HeifImageGetPlaneReadonlyFn = const uint8_t* (*)(const heif_image*, heif_channel, int*);
using HeifImageReleaseFn = void (*)(const heif_image*);

struct HeifApi
{
    void* libraryHandle = nullptr;
    HeifInitFn init = nullptr;
    HeifDeinitFn deinit = nullptr;
    HeifContextAllocFn contextAlloc = nullptr;
    HeifContextFreeFn contextFree = nullptr;
    HeifContextReadFromFileFn contextReadFromFile = nullptr;
    HeifContextGetPrimaryImageHandleFn contextGetPrimaryImageHandle = nullptr;
    HeifContextGetNumberOfTopLevelImagesFn contextGetNumberOfTopLevelImages = nullptr;
    HeifContextGetListOfTopLevelImageIDsFn contextGetListOfTopLevelImageIDs = nullptr;
    HeifContextGetImageHandleFn contextGetImageHandle = nullptr;
    HeifImageHandleReleaseFn imageHandleRelease = nullptr;
    HeifImageHandleGetWidthFn imageHandleGetWidth = nullptr;
    HeifImageHandleGetHeightFn imageHandleGetHeight = nullptr;
    HeifDecodeImageFn decodeImage = nullptr;
    HeifImageGetPlaneReadonlyFn imageGetPlaneReadonly = nullptr;
    HeifImageReleaseFn imageRelease = nullptr;

    ~HeifApi()
    {
        if (libraryHandle != nullptr) {
            if (deinit != nullptr) {
                deinit();
            }
            dlclose(libraryHandle);
        }
    }
};

template <typename T>
bool LoadSymbol(void* libraryHandle, const char* name, T& outSymbol)
{
    outSymbol = reinterpret_cast<T>(dlsym(libraryHandle, name));
    return outSymbol != nullptr;
}

class StderrSilencer
{
public:
    StderrSilencer()
    {
        fflush(stderr);
        savedFd = dup(fileno(stderr));
        nullFile = fopen("/dev/null", "w");
        if (savedFd >= 0 && nullFile != nullptr) {
            dup2(fileno(nullFile), fileno(stderr));
            active = true;
        }
    }

    ~StderrSilencer()
    {
        if (active) {
            fflush(stderr);
            dup2(savedFd, fileno(stderr));
        }
        if (savedFd >= 0) {
            close(savedFd);
        }
        if (nullFile != nullptr) {
            fclose(nullFile);
        }
    }

private:
    int savedFd = -1;
    FILE* nullFile = nullptr;
    bool active = false;
};

HeifApi* GetHeifApi()
{
    static HeifApi api;
    static bool attemptedLoad = false;
    if (attemptedLoad) {
        return api.libraryHandle != nullptr ? &api : nullptr;
    }
    attemptedLoad = true;

    api.libraryHandle = dlopen("libheif.so.1", RTLD_LAZY);
    if (api.libraryHandle == nullptr) {
        return nullptr;
    }

    if (!LoadSymbol(api.libraryHandle, "heif_init", api.init) ||
        !LoadSymbol(api.libraryHandle, "heif_deinit", api.deinit) ||
        !LoadSymbol(api.libraryHandle, "heif_context_alloc", api.contextAlloc) ||
        !LoadSymbol(api.libraryHandle, "heif_context_free", api.contextFree) ||
        !LoadSymbol(api.libraryHandle, "heif_context_read_from_file", api.contextReadFromFile) ||
        !LoadSymbol(api.libraryHandle, "heif_context_get_primary_image_handle", api.contextGetPrimaryImageHandle) ||
        !LoadSymbol(api.libraryHandle, "heif_context_get_number_of_top_level_images", api.contextGetNumberOfTopLevelImages) ||
        !LoadSymbol(api.libraryHandle, "heif_context_get_list_of_top_level_image_IDs", api.contextGetListOfTopLevelImageIDs) ||
        !LoadSymbol(api.libraryHandle, "heif_context_get_image_handle", api.contextGetImageHandle) ||
        !LoadSymbol(api.libraryHandle, "heif_image_handle_release", api.imageHandleRelease) ||
        !LoadSymbol(api.libraryHandle, "heif_image_handle_get_width", api.imageHandleGetWidth) ||
        !LoadSymbol(api.libraryHandle, "heif_image_handle_get_height", api.imageHandleGetHeight) ||
        !LoadSymbol(api.libraryHandle, "heif_decode_image", api.decodeImage) ||
        !LoadSymbol(api.libraryHandle, "heif_image_get_plane_readonly", api.imageGetPlaneReadonly) ||
        !LoadSymbol(api.libraryHandle, "heif_image_release", api.imageRelease)) {
        dlclose(api.libraryHandle);
        api.libraryHandle = nullptr;
        return nullptr;
    }

    if (api.init != nullptr) {
        const heif_error initResult = api.init(nullptr);
        if (initResult.code != heif_error_Ok) {
            dlclose(api.libraryHandle);
            api.libraryHandle = nullptr;
            return nullptr;
        }
    }

    return &api;
}

wxBitmap LoadWithLibHeif(const wxString& path, wxString& errorMessage)
{
    HeifApi* api = GetHeifApi();
    if (api == nullptr) {
        errorMessage = "libheif runtime is unavailable.";
        return wxBitmap();
    }

    StderrSilencer silencer;

    wxCharBuffer utf8Path = path.ToUTF8();
    if (utf8Path.data() == nullptr) {
        errorMessage = "The selected path could not be converted to UTF-8.";
        return wxBitmap();
    }

    heif_context* context = api->contextAlloc();
    if (context == nullptr) {
        errorMessage = "Failed to allocate a HEIF context.";
        return wxBitmap();
    }

    heif_error error;
    error = api->contextReadFromFile(context, utf8Path.data(), nullptr);
    if (error.code != heif_error_Ok) {
        errorMessage = error.message != nullptr ? wxString::FromUTF8(error.message) : "Failed to read HEIC data.";
        api->contextFree(context);
        return wxBitmap();
    }

    int imageCount = 0;
    imageCount = api->contextGetNumberOfTopLevelImages(context);

    std::vector<int> imageIds;
    if (imageCount > 0) {
        imageIds.resize(imageCount);
        imageCount = api->contextGetListOfTopLevelImageIDs(context, imageIds.data(), imageCount);
    }

    auto tryDecodeHandle = [&](heif_image_handle* handle, wxBitmap& outBitmap, wxString& outError) -> bool {
        if (handle == nullptr) {
            outError = "Failed to get an image handle.";
            return false;
        }

        const int width = api->imageHandleGetWidth(handle);
        const int height = api->imageHandleGetHeight(handle);
        if (width <= 0 || height <= 0) {
            outError = "The decoded image has invalid dimensions.";
            api->imageHandleRelease(handle);
            return false;
        }

        heif_image* image = nullptr;
        error = api->decodeImage(handle,
                                 &image,
                                 heif_colorspace_RGB,
                                 heif_chroma_interleaved_RGBA,
                                 nullptr);
        api->imageHandleRelease(handle);
        if (error.code != heif_error_Ok || image == nullptr) {
            outError = error.message != nullptr ? wxString::FromUTF8(error.message) : "Failed to decode the HEIC image.";
            return false;
        }

        int decodedStride = 0;
        const uint8_t* pixels = api->imageGetPlaneReadonly(image, heif_channel_interleaved, &decodedStride);
        if (pixels == nullptr || decodedStride <= 0) {
            outError = "Decoded image did not expose an interleaved pixel plane.";
            api->imageRelease(image);
            return false;
        }

        wxImage wxImageData(width, height);
        if (!wxImageData.IsOk()) {
            outError = "Failed to allocate a wxImage buffer.";
            api->imageRelease(image);
            return false;
        }

        unsigned char* destination = wxImageData.GetData();
        if (destination == nullptr) {
            outError = "Failed to access the wxImage RGB buffer.";
            api->imageRelease(image);
            return false;
        }

        wxImageData.InitAlpha();
        unsigned char* alpha = wxImageData.GetAlpha();

        for (int y = 0; y < height; ++y) {
            const uint8_t* sourceRow = pixels + (static_cast<size_t>(y) * decodedStride);
            unsigned char* rgbRow = destination + (static_cast<size_t>(y) * width * 3);
            unsigned char* alphaRow = alpha + (static_cast<size_t>(y) * width);

            for (int x = 0; x < width; ++x) {
                const size_t sourceIndex = static_cast<size_t>(x) * 4;
                const size_t targetIndex = static_cast<size_t>(x) * 3;
                rgbRow[targetIndex + 0] = sourceRow[sourceIndex + 0];
                rgbRow[targetIndex + 1] = sourceRow[sourceIndex + 1];
                rgbRow[targetIndex + 2] = sourceRow[sourceIndex + 2];
                alphaRow[x] = sourceRow[sourceIndex + 3];
            }
        }

        api->imageRelease(image);
        outBitmap = wxBitmap(wxImageData);
        return outBitmap.IsOk();
    };

    wxBitmap bitmap;
    wxString lastError = "Failed to decode the HEIC image.";

    for (int index = 0; index < imageCount; ++index) {
        heif_image_handle* handle = nullptr;
        error = api->contextGetImageHandle(context, imageIds[index], &handle);
        if (error.code != heif_error_Ok || handle == nullptr) {
            lastError = error.message != nullptr ? wxString::FromUTF8(error.message) : lastError;
            continue;
        }

        wxString decodeError;
        if (tryDecodeHandle(handle, bitmap, decodeError)) {
            api->contextFree(context);
            return bitmap;
        }

        if (!decodeError.IsEmpty()) {
            lastError = decodeError;
        }
    }

    heif_image_handle* primaryHandle = nullptr;
    error = api->contextGetPrimaryImageHandle(context, &primaryHandle);
    if (error.code == heif_error_Ok && primaryHandle != nullptr) {
        if (tryDecodeHandle(primaryHandle, bitmap, lastError)) {
            api->contextFree(context);
            return bitmap;
        }
    } else if (error.message != nullptr) {
        lastError = wxString::FromUTF8(error.message);
    }

    api->contextFree(context);
    errorMessage = lastError;
    return wxBitmap();
}

wxBitmap LoadHeicBitmap(const wxString& path, wxString& errorMessage)
{
    return LoadWithLibHeif(path, errorMessage);
}

class ImageCanvas : public wxScrolledWindow
{
public:
    explicit ImageCanvas(wxWindow* parent)
        : wxScrolledWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE)
    {
        SetBackgroundColour(*wxWHITE);
        SetScrollRate(10, 10);
        Bind(wxEVT_PAINT, &ImageCanvas::OnPaint, this);
    }

    void ShowBitmap(const wxBitmap& bitmap)
    {
        m_bitmap = bitmap;
        if (m_bitmap.IsOk()) {
            SetVirtualSize(m_bitmap.GetWidth(), m_bitmap.GetHeight());
        } else {
            SetVirtualSize(GetClientSize());
        }
        Refresh();
    }

private:
    void OnPaint(wxPaintEvent& event)
    {
        wxPaintDC dc(this);
        PrepareDC(dc);
        dc.Clear();

        if (m_bitmap.IsOk()) {
            dc.DrawBitmap(m_bitmap, 0, 0, true);
        }
    }

    wxBitmap m_bitmap;
};

class MainFrame : public wxFrame
{
public:
    MainFrame()
        : wxFrame(nullptr, wxID_ANY, "HEIC Viewer", wxDefaultPosition, wxSize(1000, 800))
    {
        auto* menuBar = new wxMenuBar();
        auto* fileMenu = new wxMenu();
        fileMenu->Append(wxID_OPEN, "&Open\tCtrl+O");
        fileMenu->AppendSeparator();
        fileMenu->Append(wxID_EXIT, "E&xit\tCtrl+Q");
        menuBar->Append(fileMenu, "&File");
        SetMenuBar(menuBar);

        CreateStatusBar();
        SetStatusText("Open a .heic file to view it.");

        m_canvas = new ImageCanvas(this);

        Bind(wxEVT_MENU, &MainFrame::OnOpen, this, wxID_OPEN);
        Bind(wxEVT_MENU, &MainFrame::OnExit, this, wxID_EXIT);
    }

private:
    void OnOpen(wxCommandEvent&)
    {
        wxFileDialog dialog(
            this,
            "Open image",
            wxEmptyString,
            wxEmptyString,
            "HEIC images (*.heic;*.heif)|*.heic;*.heif|All files (*.*)|*.*",
            wxFD_OPEN | wxFD_FILE_MUST_EXIST);

        if (dialog.ShowModal() != wxID_OK) {
            return;
        }

        wxString errorMessage;
        wxBitmap bitmap = LoadHeicBitmap(dialog.GetPath(), errorMessage);
        if (!bitmap.IsOk()) {
            wxMessageBox(errorMessage, "Failed to open image", wxOK | wxICON_ERROR, this);
            return;
        }

        m_canvas->ShowBitmap(bitmap);
        SetStatusText(dialog.GetPath());
    }

    void OnExit(wxCommandEvent&)
    {
        Close(true);
    }

    ImageCanvas* m_canvas = nullptr;
};

class HeicViewerApp : public wxApp
{
public:
    bool OnInit() override
    {
        auto* frame = new MainFrame();
        frame->Show(true);
        return true;
    }
};

} // namespace

wxIMPLEMENT_APP(HeicViewerApp);
