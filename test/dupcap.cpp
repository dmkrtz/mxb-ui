// dupcap: records what the screen really shows (DXGI Desktop Duplication = the composed picture, including the
// HTML layer), frame by frame with timestamps, for finding flashes, blank frames and stutter.
//   dupcap.exe <outdir> <ms> [<delayMs> <command line>]...
// Every frame that differs from the one before is saved as <outdir>\f<nnnnn>_<ms>.bmp (scaled to 1/4); frames.csv
// lists every presented frame (time, frames accumulated by Windows, saved or same). Commands are started (not waited
// for) at their delay after the recording began, e.g. the game or wintool key presses.
// Build: g++ -O2 -std=c++17 dupcap.cpp -o dupcap.exe -ld3d11 -ldxgi -static
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <cstdio>
#include <string>
#include <vector>

static void SaveBmp(const std::wstring& path, const std::vector<unsigned char>& px, int w, int h) {
    BITMAPFILEHEADER fh = {}; BITMAPINFOHEADER ih = {};
    ih.biSize = sizeof ih; ih.biWidth = w; ih.biHeight = -h; ih.biPlanes = 1; ih.biBitCount = 24; ih.biCompression = BI_RGB;
    const int stride = (w * 3 + 3) & ~3;
    ih.biSizeImage = stride * h;
    fh.bfType = 0x4D42; fh.bfOffBits = sizeof fh + sizeof ih; fh.bfSize = fh.bfOffBits + ih.biSizeImage;
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return;
    fwrite(&fh, sizeof fh, 1, f); fwrite(&ih, sizeof ih, 1, f);
    std::vector<unsigned char> row(stride);
    for (int y = 0; y < h; y++) { memcpy(row.data(), &px[(size_t)y * w * 3], (size_t)w * 3); fwrite(row.data(), 1, stride, f); }
    fclose(f);
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) { fwprintf(stderr, L"dupcap <outdir> <ms> [<delayMs> <command>]...\n"); return 2; }
    std::wstring dir = argv[1]; const int dur = _wtoi(argv[2]);
    int scale = 4;   // "<ms>/2": frames at 1/2 instead of 1/4 (details such as focus rings)
    if (const wchar_t* sl = wcschr(argv[2], L'/')) { scale = _wtoi(sl + 1); if (scale < 1 || scale > 8) scale = 4; }
    CreateDirectoryW(dir.c_str(), nullptr);
    struct Cmd { int at; std::wstring line; bool done; };
    std::vector<Cmd> cmds;
    for (int i = 3; i + 1 < argc; i += 2) cmds.push_back({ _wtoi(argv[i]), argv[i + 1], false });

    ID3D11Device* dev = nullptr; ID3D11DeviceContext* ctx = nullptr;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx)) &&
        FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx))) { printf("no d3d11\n"); return 1; }
    IDXGIDevice* xd = nullptr; dev->QueryInterface(__uuidof(IDXGIDevice), (void**)&xd);
    IDXGIAdapter* ad = nullptr; xd->GetAdapter(&ad);
    IDXGIOutputDuplication* dup = nullptr; IDXGIOutput1* o1keep = nullptr;
    // the primary output (desktop origin 0,0) on any adapter
    IDXGIFactory1* fac = nullptr; CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&fac);
    for (UINT a = 0; !dup; a++) {
        IDXGIAdapter1* ad1 = nullptr;
        if (fac->EnumAdapters1(a, &ad1) == DXGI_ERROR_NOT_FOUND) break;
        for (UINT o = 0; !dup; o++) {
            IDXGIOutput* out = nullptr;
            if (ad1->EnumOutputs(o, &out) == DXGI_ERROR_NOT_FOUND) break;
            DXGI_OUTPUT_DESC od; out->GetDesc(&od);
            if (od.DesktopCoordinates.left == 0 && od.DesktopCoordinates.top == 0) {
                if (ctx) { ctx->Release(); dev->Release(); }
                D3D11CreateDevice(ad1, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx);
                IDXGIOutput1* o1 = nullptr; out->QueryInterface(__uuidof(IDXGIOutput1), (void**)&o1);
                HRESULT hr = o1 ? o1->DuplicateOutput(dev, &dup) : E_FAIL;
                printf("output %ls: duplicate 0x%08lx\n", od.DeviceName, hr);
                o1keep = o1;
            }
            out->Release();
        }
        ad1->Release();
    }
    if (!dup) { printf("no duplication\n"); return 1; }
    DXGI_OUTDUPL_DESC dd; dup->GetDesc(&dd);
    int W = dd.ModeDesc.Width, H = dd.ModeDesc.Height, w = W / scale, h = H / scale;
    printf("mode %dx%d, saving %dx%d\n", W, H, w, h);
    D3D11_TEXTURE2D_DESC td = {}; td.Width = W; td.Height = H; td.MipLevels = 1; td.ArraySize = 1; td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_STAGING; td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ID3D11Texture2D* stage = nullptr; dev->CreateTexture2D(&td, nullptr, &stage);

    FILE* csv = _wfopen((dir + L"\\frames.csv").c_str(), L"w");
    fprintf(csv, "ms,accumulated,saved,file\n");
    LARGE_INTEGER fq, t0, t; QueryPerformanceFrequency(&fq); QueryPerformanceCounter(&t0);
    std::vector<unsigned char> small((size_t)w * h * 3), prev;
    int n = 0, saved = 0;
    for (;;) {
        QueryPerformanceCounter(&t);
        const double ms = (t.QuadPart - t0.QuadPart) * 1000.0 / fq.QuadPart;
        if (ms > dur) break;
        for (auto& c : cmds) if (!c.done && ms >= c.at) {
            c.done = true;
            STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi;
            std::wstring line = c.line;
            if (CreateProcessW(nullptr, &line[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
            fprintf(csv, "%.1f,cmd,,%ls\n", ms, c.line.c_str());
        }
        DXGI_OUTDUPL_FRAME_INFO fi; IDXGIResource* res = nullptr;
        HRESULT hr = dup->AcquireNextFrame(50, &fi, &res);
        if (hr == DXGI_ERROR_WAIT_TIMEOUT) continue;
        if (hr == DXGI_ERROR_ACCESS_LOST || hr == DXGI_ERROR_INVALID_CALL) {   // mode change / fullscreen switch: duplicate again
            fprintf(csv, "%.1f,access lost,,\n", ms);
            dup->Release(); dup = nullptr;
            while (!dup) {
                Sleep(20);
                QueryPerformanceCounter(&t);
                if ((t.QuadPart - t0.QuadPart) * 1000.0 / fq.QuadPart > dur) break;
                if (FAILED(o1keep->DuplicateOutput(dev, &dup))) dup = nullptr;
            }
            if (!dup) break;
            dup->GetDesc(&dd);
            if ((int)dd.ModeDesc.Width != W || (int)dd.ModeDesc.Height != H) {
                W = dd.ModeDesc.Width; H = dd.ModeDesc.Height; w = W / scale; h = H / scale;
                td.Width = W; td.Height = H; stage->Release(); dev->CreateTexture2D(&td, nullptr, &stage);
                small.assign((size_t)w * h * 3, 0); prev.clear();
            }
            QueryPerformanceCounter(&t);
            fprintf(csv, "%.1f,duplicated again %dx%d,,\n", (t.QuadPart - t0.QuadPart) * 1000.0 / fq.QuadPart, W, H);
            continue;
        }
        if (FAILED(hr)) { fprintf(csv, "%.1f,error 0x%08lx,,\n", ms, hr); break; }
        if (fi.LastPresentTime.QuadPart) {
            ID3D11Texture2D* tex = nullptr; res->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&tex);
            ctx->CopyResource(stage, tex); tex->Release();
            D3D11_MAPPED_SUBRESOURCE m;
            if (SUCCEEDED(ctx->Map(stage, 0, D3D11_MAP_READ, 0, &m))) {
                for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
                    unsigned s[3] = {};
                    for (int yy = 0; yy < scale; yy++) {
                        const unsigned char* p = (const unsigned char*)m.pData + (size_t)(y * scale + yy) * m.RowPitch + (size_t)x * 4 * scale;
                        for (int xx = 0; xx < scale; xx++) { s[0] += p[xx * 4]; s[1] += p[xx * 4 + 1]; s[2] += p[xx * 4 + 2]; }
                    }
                    unsigned char* d = &small[((size_t)y * w + x) * 3];
                    const unsigned n2 = (unsigned)(scale * scale);
                    d[0] = (unsigned char)(s[0] / n2); d[1] = (unsigned char)(s[1] / n2); d[2] = (unsigned char)(s[2] / n2);
                }
                ctx->Unmap(stage, 0);
                bool same = small == prev;
                if (!same) {
                    wchar_t name[64]; swprintf(name, 64, L"f%05d_%06d.bmp", n, (int)ms);
                    SaveBmp(dir + L"\\" + name, small, w, h); prev = small; saved++;
                    fprintf(csv, "%.1f,%u,1,%ls\n", ms, fi.AccumulatedFrames, name);
                } else fprintf(csv, "%.1f,%u,0,\n", ms, fi.AccumulatedFrames);
                n++;
            }
        }
        res->Release(); dup->ReleaseFrame();
    }
    fclose(csv);
    printf("%d frames, %d saved\n", n, saved);
    return 0;
}
