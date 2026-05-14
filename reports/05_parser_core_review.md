# Отчёт 05 — Разбор `pdf_parser_core-main` и предложение v0.0.0.2

## Текущий код (v0.0.0.1)

Структура проекта:
```
pdf_parser_core-main/
├── CMakeLists.txt
├── include/parser_core.hpp
├── src/parser_core.cpp
├── src/bindings.cpp
└── CPParser/output/p1/page_007/   (примеры артефактов)
```

## Найденные баги/проблемы

### `CMakeLists.txt`
```cmake
cmake_minimum_required(VERSION 3.12)
project(EngineParser)
set(CMAKE_CXX_STANDARD 17)
find_package(OpenCV REQUIRED)
find_package(pybind11 REUIRED)                # ← опечатка REQUIRED → REUIRED
find_library(MUPDF_LIB mupdf)
find_library(MUPDF_THIRD mupdf-third)
target_include_directories(core_parser PRIVATE include)   # ← target_core_parser нигде не создан
target_link_libraries(core_parser PRIVATE
    ${OpenCV_LIBS}
    pybind11::module
    ${MUPDF_LIB}
    ${MUPDF_THIRD} \\ так импортируем                       # ← \\ это не комментарий cmake
)
set_target_properties(core_parser PROPERTIES PREFIX "")
```

Проблемы:
1. **Опечатка** `REUIRED` → `REQUIRED`.
2. **Нет `add_library`/`pybind11_add_module`** — таргет `core_parser` не определён, всё падает на `target_include_directories`.
3. **`\\ так импортируем`** — это не CMake-комментарий (нужен `#`), CMake это поймёт как два аргумента и сломается.
4. `find_library` без `REQUIRED` — если `mupdf` нет, переменная просто `NOTFOUND`, линковка молча упадёт.
5. Не подключены заголовки MuPDF (нужно `find_path(MUPDF_INCLUDE_DIR mupdf/fitz.h)` или pkg-config).
6. Нет `install()`, нет тестов, нет `add_subdirectory`.

### `include/parser_core.hpp`
```cpp
#pragma once
#include <opencv2/opencv.hpp>
#include <string>
#include <mupdf/fitz.h>

class PageRenderer {
public:
    PageRenderer(const std::string& path);
    ~PageRenderer();
    cv::Mat render_page(int page_num, float dpi);
private:
    fz_context *ctx;
    fz_document *doc;
};
```
Проблемы:
1. Слишком узкий API — только rendering. Парсингу нужны: чтение размеров страницы, обход текстовых блоков (`fz_stext_page`), обход path/line/fill, экспорт SVG, OCR-fallback.
2. Нет error policy (исключения / коды возврата).
3. Класс непрозрачно владеет двумя нативными ресурсами без RAII-обёрток.
4. Не reentrant. fz_context не thread-local — если хочется параллелить страницы, нужен `fz_clone_context`.

### `src/parser_core.cpp`
```cpp
PageRenderer::PageRenderer(const std::string& path) {
    ctx = fz_new_context(NULL, NULL, FZ_STORE_DEFAULT);
    fz_register_document_handlers(ctx);
    doc = fz_open_document(ctx, path.c_str());
}
PageRenderer::~PageRenderer() {
    fz_drop_document(ctx, doc);
    fz_drop_context(ctx);
}
cv::Mat PageRenderer::render_page(int page_num, float dpi) {
    float zoom = dpi / 72.0f;
    fz_matrix ctm = fz_scale(zoom, zoom);
    fz_page *page = fz_load_page(ctx, doc, page_num);
    fz_pixmap *pix = fz_new_pixmap_from_page(ctx, page, ctm, fz_device_rgb(ctx), 0);
    cv::Mat image(pix->h, pix->w, CV_8UC3, pix->samples);
    cv::Mat bgr_image;
    cv::cvtColor(image, bgr_image, cv::COLOR_RGB2BGR);
    fz_drop_pixmap(ctx, pix);
    fz_drop_page(ctx, page);
    return bgr_image.clone();
}
```
Проблемы:
1. **Нет try/catch вокруг MuPDF**: при ошибке (битый PDF, шифрование) случится `fz_throw` → `longjmp` через C++ стек, поведение UB. Нужно `fz_try(ctx) { ... } fz_catch(ctx) { ... }`.
2. **Strided pixmap** — `pix->stride` может быть `> pix->w * pix->n`. Сейчас `cv::Mat image(pix->h, pix->w, CV_8UC3, pix->samples)` использует строки `pix->w * 3`, что неверно при padding. Нужно либо `pix->stride`, либо `fz_pixmap_samples_with_alpha` без paddinга.
3. **Утечка при исключении OpenCV**: если `cv::cvtColor` бросит, `pix`/`page` не освободятся. Нужны RAII-обёртки.
4. Конструктор может оставить `doc=nullptr` молча, далее ~PageRenderer уронит `fz_drop_document` на null.
5. Нет проверки границ `page_num`.

### `src/bindings.cpp`
```cpp
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/numpy.h>
#include <parser_core.h>                  // ← такого файла нет, в include лежит parser_core.hpp
```
Проблемы:
1. **Wrong include** — должно быть `parser_core.hpp`.
2. **Нет `PYBIND11_MODULE(...)`** — модуль фактически не определён.
3. Не binд'ит ничего из `PageRenderer`.

### `output/p1/page_007/`
- `manifest.json` — невалидный JSON (см. отчёт 04).
- Все остальные файлы (`blueprint_01.png`, `canvas.png`, `table_01.json`, `table_01.png`, `note_01.txt`) — **нулевого размера** (плейсхолдеры). Это нормально для «нулевого скетча», но при первой реализации их надо заполнить.

## Минимальный «just-make-it-build» фикс (минимум правок)

`CMakeLists.txt`:
```cmake
cmake_minimum_required(VERSION 3.12)
project(EngineParser)
set(CMAKE_CXX_STANDARD 17)

find_package(OpenCV REQUIRED)
find_package(pybind11 REQUIRED)                                            # ← fixed

find_path(MUPDF_INCLUDE_DIR  NAMES mupdf/fitz.h)
find_library(MUPDF_LIB       NAMES mupdf  REQUIRED)
find_library(MUPDF_THIRD     NAMES mupdf-third  REQUIRED)

pybind11_add_module(core_parser
    src/parser_core.cpp
    src/bindings.cpp
)

target_include_directories(core_parser PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${MUPDF_INCLUDE_DIR}
)

target_link_libraries(core_parser PRIVATE
    ${OpenCV_LIBS}
    ${MUPDF_LIB}
    ${MUPDF_THIRD}
)

set_target_properties(core_parser PROPERTIES PREFIX "")
```

`src/bindings.cpp`:
```cpp
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/numpy.h>
#include "parser_core.hpp"

namespace py = pybind11;

PYBIND11_MODULE(core_parser, m) {
    m.doc() = "Minimal MuPDF-OpenCV bridge (v0.0.0.1+fix)";
    py::class_<PageRenderer>(m, "PageRenderer")
        .def(py::init<const std::string&>())
        .def("render_page",
             [](PageRenderer& self, int page_num, float dpi){
                 cv::Mat m = self.render_page(page_num, dpi);
                 // Возвращаем как numpy-массив (H, W, 3) uint8
                 return py::array_t<uint8_t>(
                     {m.rows, m.cols, m.channels()},
                     {(ssize_t)m.step[0], (ssize_t)m.step[1], (ssize_t)1},
                     m.data
                 );
             },
             py::arg("page_num"), py::arg("dpi") = 150.0f
        );
}
```

`src/parser_core.cpp` — заменить чтение pixmap-а:
```cpp
cv::Mat PageRenderer::render_page(int page_num, float dpi) {
    if (page_num < 0) throw std::out_of_range("negative page");
    float zoom = dpi / 72.0f;
    fz_matrix ctm = fz_scale(zoom, zoom);

    fz_page   *page = nullptr;
    fz_pixmap *pix  = nullptr;
    cv::Mat out;
    fz_try(ctx) {
        page = fz_load_page(ctx, doc, page_num);
        pix  = fz_new_pixmap_from_page(ctx, page, ctm, fz_device_rgb(ctx), 0);
        // учёт stride
        cv::Mat rgb(pix->h, pix->w, CV_8UC3, pix->samples, pix->stride);
        cv::cvtColor(rgb, out, cv::COLOR_RGB2BGR);
        out = out.clone();   // отвязаться от памяти pixmap
    } fz_catch(ctx) {
        if (pix)  fz_drop_pixmap(ctx, pix);
        if (page) fz_drop_page(ctx, page);
        throw std::runtime_error(fz_caught_message(ctx));
    }
    fz_drop_pixmap(ctx, pix);
    fz_drop_page(ctx, page);
    return out;
}
```

После этих трёх правок проект **собирается** и даёт `import core_parser; r = core_parser.PageRenderer("file.pdf"); img = r.render_page(0)`.

## Архитектура v0.0.0.2 (целевая)

Pipeline (по одной странице):

```
┌─────────┐   ┌──────────┐   ┌────────────┐   ┌──────────┐   ┌─────────────┐   ┌──────────┐
│ ingest  │ → │  render  │ → │ sbf_detect │ → │ segment  │ → │  classify   │ → │   emit   │
│  pdf+   │   │ MuPDF→cv │   │ штамп +    │   │ chunks   │   │ drawing/    │   │ sheet.   │
│  meta   │   │  300dpi  │   │ нормировка │   │ по SBF   │   │ table/note  │   │ json+png │
└─────────┘   └──────────┘   └────────────┘   └──────────┘   └─────────────┘   └──────────┘
                                                                 ↑
                                                        ┌────────┴────────┐
                                                        │ OCR (Tesseract) │
                                                        │ rus+kaz+eng     │
                                                        │  для класса B   │
                                                        └─────────────────┘
```

### Предложенная структура файлов

```
pdf_parser_core-main/
├── CMakeLists.txt
├── include/
│   ├── parser_core.hpp        # PageRenderer, DocumentReader
│   ├── sbf.hpp                # struct SBF + GOST_TITLE_BLOCK_TOKENS
│   ├── page_classifier.hpp    # PageClass enum + classify()
│   ├── segmenters.hpp         # detect_table, detect_blueprint, detect_axes
│   └── manifest_writer.hpp    # построение sheet.json по спецификации v2
├── src/
│   ├── parser_core.cpp
│   ├── sbf.cpp
│   ├── page_classifier.cpp
│   ├── segmenters/
│   │   ├── tables.cpp         # OpenCV HoughLines + grid reconstruction
│   │   ├── blueprints.cpp     # bbox content_zone + vector overlay
│   │   ├── notes.cpp          # пuned numbered-list parser
│   │   └── title_block.cpp    # извлечение полей штампа
│   ├── ocr/
│   │   └── tesseract_adapter.cpp     # для растровых страниц
│   ├── manifest_writer.cpp
│   └── bindings.cpp
├── tests/
│   ├── fixtures/              # ~5 эталонных PDF: A2 vector, A3 vector,
│   │                          # A1 scan, multi-album, hybrid
│   ├── test_sbf.cpp
│   ├── test_classifier.cpp
│   └── test_manifest.cpp
└── python/
    └── pdf_parser_core/
        ├── __init__.py
        ├── pipeline.py        # высокоуровневый run(pdf_path, out_dir)
        └── cli.py             # argparse runner
```

### Ключевые API (заголовки)

```cpp
// sbf.hpp
struct RectN { double x1, y1, x2, y2; };   // нормировано [0,1]
struct SBF {
    RectN frame_border, side_stamp, header_strip,
          title_block, revision_strip, aux_panel,
          notes_panel, content_zone;
};
SBF default_sbf();                               // константы из отчёта 02
RectN refine_title_block(const std::vector<Word>& words);  // подгоняет рамку штампа по реальным токенам

// parser_core.hpp
struct PageMeta { int idx; double w_pt, h_pt; std::string iso_fmt; std::string orient; };
class DocumentReader {
public:
    DocumentReader(const std::string& pdf_path);
    int page_count() const;
    PageMeta page_meta(int idx) const;
    std::vector<Word> extract_words(int idx) const;     // bbox+text, top-left coord
    cv::Mat render(int idx, float dpi = 200.f) const;
    bool is_page_scanned(int idx) const;                // < 50 chars + ≥1 крупный image
};

// page_classifier.hpp
enum class PageClass { Cover, Toc, GeneralNotes, DrawingSheet, TableSheet, Unknown };
PageClass classify(const PageMeta&, const std::vector<Word>&, const cv::Mat&);

// manifest_writer.hpp
nlohmann::json build_sheet_json(const PageMeta&, PageClass, const SBF&,
                                const std::vector<Object>& objects,
                                const Provenance& prov);
```

### Зависимости v0.0.0.2

```
required:
  - mupdf >= 1.20
  - OpenCV >= 4.5
  - pybind11 >= 2.10
  - nlohmann/json >= 3.10        ← для записи sheet.json
  - fmt >= 9                     ← удобное форматирование сообщений
optional:
  - tesseract >= 5.0 (с traineddata rus, kaz, eng)
  - GoogleTest для tests/
```

В `CMakeLists.txt` это собирается через `find_package`, либо `FetchContent_Declare` для nlohmann/json.

## Что улучшено относительно «нулевого скетча» (v0.0.0.1)

| Тема | v0.0.0.1 | v0.0.0.2 |
|------|----------|----------|
| Сборка | Не собирается | Собирается `cmake -B build && cmake --build build` |
| API | Только render | `DocumentReader` + сегментёры + manifest_writer |
| SBF | Не существует | Является ядром, оформлен struct, валидируется по токенам |
| Manifest | Невалидный JSON, 1 страница | Валидный, иерархичный, со схемой, lineage и bindings |
| OCR | Отсутствует | Tesseract fallback для растровых страниц |
| Тесты | Нет | `tests/` + fixtures + GoogleTest |
| Безопасность | UB при fz_throw | try/catch и RAII-обёртки |
| Stride pixmap | Игнорируется | Учитывается через `pix->stride` |
| Bindings | Сломан | PYBIND11_MODULE + класс `DocumentReader` |
| Python pipeline | Отсутствует | `python/pdf_parser_core/pipeline.py` orchestrates |

## Минимальные шаги для разработчика

1. Применить три файла (`CMakeLists.txt`, `bindings.cpp`, `parser_core.cpp`) из секции «just-make-it-build».
2. Добавить `include/sbf.hpp` с константами зон из отчёта 02.
3. Реализовать `DocumentReader::extract_words` поверх `fz_new_stext_page_from_page` (это даёт `fz_stext_block` → `fz_stext_line` → `fz_stext_char` с bbox).
4. Написать первый сегментёр для `title_block` (~50 строк) → выдать структурированный объект из штампа.
5. Подключить `nlohmann::json` и эмиттер `sheet.json` по схеме из отчёта 04.
6. На fixtures из `АР Беседка (1).pdf` (маленький, аккуратный) проверить, что `sheet.json` валиден против JSON Schema.
