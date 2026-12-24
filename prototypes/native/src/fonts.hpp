#pragma once

inline constexpr wchar_t uiFamily[] = L"Selawik", monoFamily[] = L"DM Mono";
inline constexpr const wchar_t *operatorNames[] = {L"OperatorMono-MediumItalic", L"OperatorMono-BoldItalic"};
inline wstring operatorFile(int face) {
    auto dir = profile::directory();
    return dir.empty() ? L"" : dir + L"/fonts/" + operatorNames[face] + L".otf";
}

// DirectWrite and Pango resolve medium weight differently when only two cuts exist.
constexpr int faceWeight(int weight, bool mono) {
    return !mono && weight >= 600 ? 600 : 400;
}

#ifdef _WIN32
// The private collection and EDIT face live only for this application's lifetime.
struct Fonts {
    ComPtr<IDWriteInMemoryFontFileLoader> loader;
    ComPtr<IDWriteFontCollection1> collection;
    ComPtr<IDWriteFactory5> factory;
    HANDLE editFace = nullptr;
    // Keep the personal font files separate from the embedded collection. Select
    // by PostScript name because these two faces use nonstandard weight values.
    struct Cut {
        ComPtr<IDWriteFontCollection1> collection;
        wstring family;
        DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_NORMAL;
    } cut[2];
    bool customMono = false;
    ComPtr<IDWriteTypography> typography;
    bool loadCut(int index) {
        auto path = operatorFile(index);
        std::replace(path.begin(), path.end(), L'/', L'\\');
        auto &c = cut[index];
        ComPtr<IDWriteFontFile> file;
        ComPtr<IDWriteFontSetBuilder1> builder;
        ComPtr<IDWriteFontSet> set;
        ComPtr<IDWriteFontFamily> family;
        ComPtr<IDWriteFont> font;
        ComPtr<IDWriteLocalizedStrings> names;
        BOOL hasName = FALSE;
        wchar_t buffer[128]{};
        if (path.empty() || GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES ||
            FAILED(factory->CreateFontFileReference(path.c_str(), nullptr, &file)) ||
            FAILED(factory->CreateFontSetBuilder(&builder)) || FAILED(builder->AddFontFile(file.Get())) ||
            FAILED(builder->CreateFontSet(&set)) || set->GetFontCount() != 1 ||
            FAILED(factory->CreateFontCollectionFromFontSet(set.Get(), &c.collection)) ||
            FAILED(c.collection->GetFontFamily(0, &family)) || FAILED(family->GetFont(0, &font)) ||
            FAILED(font->GetInformationalStrings(DWRITE_INFORMATIONAL_STRING_POSTSCRIPT_NAME, &names, &hasName)) ||
            !hasName || FAILED(names->GetString(0, buffer, 128)) || wcscmp(buffer, operatorNames[index]))
            return false;
        names.Reset();
        if (FAILED(family->GetFamilyNames(&names)) || FAILED(names->GetString(0, buffer, 128)))
            return false;
        c.family = buffer;
        c.weight = font->GetWeight();
        return true;
    }
    ~Fonts() {
        if (editFace)
            RemoveFontMemResourceEx(editFace);
        collection.Reset();
        if (factory && loader)
            factory->UnregisterFontFileLoader(loader.Get());
    }
    void load(IDWriteFactory *dw) {
        require(dw->QueryInterface(IID_PPV_ARGS(&factory)));
        require(factory->CreateInMemoryFontFileLoader(&loader));
        require(factory->RegisterFontFileLoader(loader.Get()));
        customMono = loadCut(0) && loadCut(1);
        if (customMono) {
            require(dw->CreateTypography(&typography));
            require(typography->AddFontFeature({DWRITE_FONT_FEATURE_TAG_STANDARD_LIGATURES, 1}));
            require(typography->AddFontFeature({DWRITE_FONT_FEATURE_TAG_CONTEXTUAL_ALTERNATES, 1}));
        }
        ComPtr<IDWriteFontSetBuilder1> builder;
        require(factory->CreateFontSetBuilder(&builder));
        for (int id : {3, 4, 5}) {
            auto res = FindResourceW(nullptr, MAKEINTRESOURCE(id), RT_RCDATA);
            if (!res)
                throw std::runtime_error("Missing embedded typeface.");
            ComPtr<IDWriteFontFileStream> stream;
            require(factory->UnpackFontFile(DWRITE_CONTAINER_TYPE_WOFF2,
                                            LockResource(LoadResource(nullptr, res)),
                                            SizeofResource(nullptr, res), &stream));
            UINT64 size = 0;
            require(stream->GetFileSize(&size));
            const void *data = nullptr;
            void *fragment = nullptr;
            require(stream->ReadFileFragment(&data, 0, size, &fragment));
            ComPtr<IDWriteFontFile> file;
            auto result = loader->CreateInMemoryFontFileReference(dw, data, UINT32(size), nullptr, &file);
            if (id == 3) {
                DWORD count = 0;
                editFace = AddFontMemResourceEx(const_cast<void *>(data), DWORD(size), nullptr, &count);
            }
            stream->ReleaseFileFragment(fragment);
            require(result);
            require(builder->AddFontFile(file.Get()));
        }
        ComPtr<IDWriteFontSet> set;
        require(builder->CreateFontSet(&set));
        require(factory->CreateFontCollectionFromFontSet(set.Get(), &collection));
        for (auto family : {uiFamily, monoFamily}) {
            UINT32 index = 0;
            BOOL found = FALSE;
            require(collection->FindFamilyName(family, &index, &found));
            if (!found)
                throw std::runtime_error("Missing font family.");
        }
    }
};
#else
#include <sys/mman.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_TRUETYPE_TABLES_H
// Fontconfig can read an anonymous in-memory file through /proc. Keep each descriptor open
// while Pango may lazily load its face. No fonts are installed or extracted to the desktop.
extern "C" {
extern const unsigned char _binary_art_fonts_selawk_woff2_start[], _binary_art_fonts_selawk_woff2_end[];
extern const unsigned char _binary_art_fonts_selawksb_woff2_start[], _binary_art_fonts_selawksb_woff2_end[];
extern const unsigned char _binary_art_fonts_dmmono_woff2_start[], _binary_art_fonts_dmmono_woff2_end[];
}
struct Fonts {
    vector<int> files;
    bool customMono = false;
    int weights[2] = {};
    bool loadCut(int index) {
        auto path = utf8(operatorFile(index));
        if (path.empty() || !g_file_test(path.c_str(), G_FILE_TEST_IS_REGULAR))
            return false;
        FT_Library library = nullptr;
        FT_Face face = nullptr;
        if (FT_Init_FreeType(&library))
            return false;
        if (!FT_New_Face(library, path.c_str(), 0, &face)) {
            auto os2 = static_cast<TT_OS2 *>(FT_Get_Sfnt_Table(face, ft_sfnt_os2));
            auto name = FT_Get_Postscript_Name(face);
            if (os2 && name && utf8(operatorNames[index]) == name)
                weights[index] = os2->usWeightClass;
            FT_Done_Face(face);
        }
        FT_Done_FreeType(library);
        return weights[index] && pango_font_map_add_font_file(pango_cairo_font_map_get_default(), path.c_str(), nullptr);
    }
    Fonts() {
        add(_binary_art_fonts_selawk_woff2_start, _binary_art_fonts_selawk_woff2_end);
        add(_binary_art_fonts_selawksb_woff2_start, _binary_art_fonts_selawksb_woff2_end);
        add(_binary_art_fonts_dmmono_woff2_start, _binary_art_fonts_dmmono_woff2_end);
        customMono = loadCut(0) && loadCut(1);
    }
    void add(const unsigned char *begin, const unsigned char *end) {
        // Pango can index a compressed WOFF2 yet substitute a system font when shaping it.
        // Ask FreeType for the unpacked SFNT, just as DirectWrite does on Windows.
        FT_Library library = nullptr;
        FT_Face face = nullptr;
        FT_ULong length = 0;
        if (FT_Init_FreeType(&library))
            throw std::runtime_error("Cannot initialize FreeType.");
        bool ok = !FT_New_Memory_Face(library, begin, end - begin, 0, &face) &&
                  !FT_Load_Sfnt_Table(face, 0, 0, nullptr, &length);
        vector<unsigned char> bytes(length);
        ok = ok && length && !FT_Load_Sfnt_Table(face, 0, 0, bytes.data(), &length);
        if (face)
            FT_Done_Face(face);
        FT_Done_FreeType(library);
        if (!ok)
            throw std::runtime_error("Cannot unpack embedded font.");
        int fd = memfd_create("cosmos-font.ttf", MFD_CLOEXEC);
        auto name = "/proc/self/fd/" + std::to_string(fd);
        if (fd < 0 || write(fd, bytes.data(), length) != ssize_t(length) ||
            !pango_font_map_add_font_file(pango_cairo_font_map_get_default(), name.c_str(), nullptr)) {
            if (fd >= 0)
                close(fd);
            throw std::runtime_error("Cannot load embedded font.");
        }
        files.push_back(fd);
    }
    ~Fonts() {
        for (int file : files)
            close(file);
    }
};
#endif
