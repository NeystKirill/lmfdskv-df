# Отчёт 04 — `manifest.json` v2 (базовый линковщик)

## Что не так с v1

Исходный файл `pdf_parser_core-main/CPParser/output/p1/page_007/manifest.json`:

```json
{
  "page": 7,
  "sheet_codes": "AP-4",
  "found_objects" : [
    {
      "id": "tab_01",
      "type": "table",
      "row_columns": [9, 3],
      "contains_img": "False",
      "img_path": "table_01.png",
      "img_cordinates": [1500, 200, 2100, 800], // координаты на листе
      "bind": ["blueprint_01"],           // Прямая связь: таблица относится к этому чертежу
      ...
    }
  ]
}
```

Проблемы:
1. **Невалидный JSON** — есть `// комментарии`, JSON их не поддерживает (нужен JSON5 или убрать).
2. `contains_img: "False"` — строка, а не bool.
3. `img_cordinates` — опечатка, а ещё — это пиксели или points? система отсчёта не задана.
4. Нет иерархии: один лист есть, а где project, album, всё остальное?
5. `sheet_codes` — множественное число, но значение одно.
6. У объектов разные ключи (`row_columns` есть у table, `mark` у table, а у blueprint нет).
7. Нет версии схемы и провенанса (какая версия парсера, dpi, страница исходного pdf и т.п.).
8. Связь односторонняя: blueprint ссылается на table, а у table нет обратной ссылки.
9. Нет описания SBF — потребитель не знает, к какой системе координат привязка.

## Версия v2 (цели)

- **Валидный JSON**, без комментариев.
- Чёткая иерархия `project → album → sheet → object`.
- Нормированные координаты в `[0,1]` + абсолютные pt (для воспроизводимости).
- Self-describing: `$schema`, `version`, `units`, `coord_system`.
- Двусторонние связи через ID.
- Поддержка lineage: какой PDF, какая страница, какой парсер.
- Поле `confidence` у каждого объекта.

## Структура (по уровням)

### Уровень 1 — `project.json` (в корне выгрузки проекта)

```json
{
  "$schema": "https://example/project.schema.json",
  "schema_version": "2.0.0",
  "id": "kz-karaganda-congress-hall-2025",
  "title": "Конгресс-холл на 1500 мест, г. Караганда",
  "code": "06-2025",
  "stage": "РП",
  "designer_org": "ТОО \"Urban Structure\"",
  "license": "ГСЛ №23028014 от 27.12.2023",
  "country": "KZ",
  "city": "Караганда",
  "year": 2025,
  "albums": [
    {"id": "alb-АР-3.1", "mark": "АР", "title": "Архитектурные решения. Альбом 3.1", "path": "albums/АР/album.json"},
    {"id": "alb-КЖ",     "mark": "КЖ", "title": "Конструкции железобетонные",         "path": "albums/КЖ/album.json"}
  ],
  "source_files": [
    {"path": "input/АР_Конгресс_холл_Караганда_-обнов_февр_2026.pdf", "sha256": "...", "pages": 75, "bytes": 52077476}
  ]
}
```

### Уровень 2 — `album.json` (один на марку/альбом)

```json
{
  "schema_version": "2.0.0",
  "id": "alb-АР-3.1",
  "project_id": "kz-karaganda-congress-hall-2025",
  "mark": "АР",
  "title": "Архитектурные решения. Альбом 3.1",
  "stage": "РП",
  "sheets_total_declared": 72,
  "sheets_total_emitted": 72,
  "table_of_contents": [
    {"sheet_id": "sh-001", "sheet_no_in_album": 1,  "page_in_pdf": 3, "title": "Общие данные (начало)"},
    {"sheet_id": "sh-005", "sheet_no_in_album": 5,  "page_in_pdf": 7, "title": "План 1-го этажа на отм. 0.000"}
  ],
  "sheets": [
    {"id": "sh-001", "path": "sheets/sh-001/sheet.json"},
    {"id": "sh-005", "path": "sheets/sh-005/sheet.json"}
  ]
}
```

### Уровень 3 — `sheet.json` (один на каждый лист альбома, заменяет старый `manifest.json`)

```json
{
  "$schema": "https://example/sheet.schema.json",
  "schema_version": "2.0.0",
  "id": "sh-005",
  "album_id": "alb-АР-3.1",
  "project_id": "kz-karaganda-congress-hall-2025",

  "source": {
    "pdf_path": "input/АР_Конгресс_холл_Караганда_-обнов_февр_2026.pdf",
    "pdf_page_index_0based": 6,
    "page_size_pt": [1683.72, 1190.52],
    "page_size_mm": [594.0, 420.0],
    "iso_format": "A2",
    "orientation": "landscape",
    "render_dpi": 300,
    "rendered_png": "render.png"
  },

  "page_class": "drawing_sheet",
  "page_class_confidence": 0.97,

  "title_block": {
    "sheet_code": "06-2025-АР",
    "sheet_title": "Блоки 1÷9. План 1-го этажа на отм. 0.000",
    "stage": "РП",
    "sheet_no": 5,
    "sheets_total": 72,
    "designer_org": "ТОО \"Urban Structure\"",
    "roles": [
      {"role": "ГИП",        "name": "Ахилова С.М.",   "signed": true,  "date": "11.2025"},
      {"role": "Проверил",   "name": "Жагипарова",     "signed": true,  "date": "11.2025"},
      {"role": "Выполнил",   "name": "Аткенов",        "signed": false, "date": null}
    ],
    "revisions": [
      {"izm": 1, "kol_uch": 3, "list": "5", "n_dok": "12-25", "podpis": null, "date": "01.2026"}
    ],
    "bbox_norm":   [0.681, 0.892, 0.998, 0.998],
    "bbox_pt":     [1147.18, 1062.18, 1680.0, 1188.0]
  },

  "sbf": {
    "version": "1.0",
    "coord_system": "top_left_norm",
    "zones": {
      "frame_border":   {"bbox_norm": [0.005, 0.005, 0.995, 0.995]},
      "side_stamp":     {"bbox_norm": [0.000, 0.050, 0.030, 0.950]},
      "header_strip":   {"bbox_norm": [0.300, 0.000, 1.000, 0.060]},
      "title_block":    {"bbox_norm": [0.660, 0.860, 1.000, 1.000]},
      "revision_strip": {"bbox_norm": [0.660, 0.860, 0.840, 0.920]},
      "aux_panel":      {"bbox_norm": [0.660, 0.060, 1.000, 0.860]},
      "notes_panel":    {"bbox_norm": [0.300, 0.700, 0.660, 0.860]},
      "content_zone":   {"bbox_norm": [0.030, 0.060, 0.660, 0.860]}
    }
  },

  "objects": [
    {
      "id": "obj-blueprint-01",
      "type": "blueprint",
      "subtype": "plan",
      "title": "План 1-го этажа на отм. 0.000",
      "scale": "1:100",
      "bbox_norm": [0.035, 0.080, 0.640, 0.820],
      "bbox_pt":   [58.9, 95.2, 1077.6, 976.2],
      "in_zone": "content_zone",
      "render_path": "obj/blueprint_01.png",
      "vector_path": "obj/blueprint_01.svg",
      "axes": {
        "horizontal":  ["1", "2", "3", "4", "5", "6", "7", "8", "9"],
        "vertical":    ["А", "Б", "В", "Г", "Д", "Е", "Ж", "И", "К", "Л", "М"]
      },
      "marks_present": ["ПР-1", "ПР-2", "ПР-3", "Дв-1", "Дв-2"],
      "confidence": 0.93,
      "refs": []
    },
    {
      "id": "obj-table-01",
      "type": "table",
      "subtype": "specification",
      "title": "Спецификация перемычек",
      "rows": 9,
      "cols": 3,
      "bbox_norm": [0.680, 0.060, 0.998, 0.350],
      "bbox_pt":   [1144.93, 71.43, 1680.36, 416.68],
      "in_zone": "aux_panel",
      "render_path": "obj/table_01.png",
      "data_path": "obj/table_01.csv",
      "data_inline": [
        ["Марка", "Обозначение", "Кол."],
        ["ПР-1",  "ГОСТ 948-2016", "12"]
      ],
      "marks_indexed": ["ПР-1", "ПР-2", "ПР-3"],
      "confidence": 0.88,
      "refs": ["obj-blueprint-01"]
    },
    {
      "id": "obj-note-01",
      "type": "note",
      "subtype": "numbered_list",
      "items": [
        "Данный лист совместить с листом АР-19.",
        "Разрез 1-1..4-4 см. лист АР-10..АР-13.",
        "Наружные стены и перегородки из газобетонных блоков АО \"ЭКОТОН\" ГОСТ 31360-2007 с утеплителем (минплита П-175кг/м3) толщ. 100мм."
      ],
      "bbox_norm": [0.345, 0.720, 0.660, 0.860],
      "in_zone": "notes_panel",
      "refs": [
        {"sheet_code": "АР-19", "kind": "see_also"},
        {"sheet_code": "АР-10", "kind": "see_also"},
        {"sheet_code": "АР-13", "kind": "see_also"}
      ],
      "confidence": 0.95
    },
    {
      "id": "obj-axis-grid",
      "type": "axis_grid",
      "horizontal_labels": ["1", "2", "3", "4", "5", "6", "7", "8", "9"],
      "vertical_labels":   ["А", "Б", "В", "Г", "Д", "Е", "Ж", "И", "К", "Л", "М"],
      "bbox_norm": [0.020, 0.070, 0.660, 0.850],
      "in_zone": "content_zone",
      "refs": ["obj-blueprint-01"],
      "confidence": 0.91
    }
  ],

  "bindings": [
    {"from": "obj-table-01",    "to": "obj-blueprint-01", "via": "mark",      "labels": ["ПР-1", "ПР-2", "ПР-3"]},
    {"from": "obj-blueprint-01","to": "obj-table-01",    "via": "back_ref",  "labels": ["ПР-1"]},
    {"from": "obj-note-01",     "to": "obj-blueprint-01","via": "spatial"},
    {"from": "obj-axis-grid",   "to": "obj-blueprint-01","via": "spatial"}
  ],

  "cross_sheet_refs": [
    {"to_sheet_code": "АР-19", "kind": "see_also"},
    {"to_sheet_code": "АР-10", "kind": "see_also"},
    {"to_sheet_code": "АР-11", "kind": "see_also"},
    {"to_sheet_code": "АР-12", "kind": "see_also"},
    {"to_sheet_code": "АР-13", "kind": "see_also"}
  ],

  "provenance": {
    "parser_name": "pdf_parser_core",
    "parser_version": "0.0.0.2",
    "extracted_at": "2026-05-14T12:34:56Z",
    "pipeline": ["ingest", "render", "sbf_detect", "segment", "classify", "ocr_fallback", "bind", "emit"],
    "warnings": []
  }
}
```

## Конвенции

| Поле | Договорённость |
|------|----------------|
| `bbox_norm` | `[x1, y1, x2, y2]` в `[0,1]`, top-left origin. **Обязательное** поле. |
| `bbox_pt` | те же координаты в pt, для воспроизводимости. **Необязательно**. |
| `coord_system` | `top_left_norm` (как у `pdftotext -bbox`) — единственный поддерживаемый |
| `id` | стабильный slug, не меняется между запусками парсера если страница не изменилась |
| `confidence` | 0..1, минимальный порог потребления — `0.5` |
| `type` enum | `blueprint`, `table`, `note`, `axis_grid`, `legend`, `dim_chain`, `callout`, `stamp`, `header`, `freeform` |
| `subtype` (для blueprint) | `plan`, `facade`, `section`, `node`, `axonometric`, `schema`, `roof_plan`, `floor_plan` |
| `subtype` (для table) | `specification`, `explication`, `vedomost`, `tep`, `revision`, `legend_table` |
| `via` (в bindings) | `mark`, `back_ref`, `spatial`, `text_ref`, `axis`, `dim`, `cross_sheet` |

## Какая папка соответствует какому JSON

```
output_root/
├── project.json
└── albums/
    └── АР/
        ├── album.json
        └── sheets/
            └── sh-005/
                ├── sheet.json
                ├── render.png
                └── obj/
                    ├── blueprint_01.png
                    ├── blueprint_01.svg
                    ├── table_01.png
                    ├── table_01.csv
                    └── note_01.txt
```

Замечание по сравнению с v1: один файл на лист (`sheet.json`) + папка `obj/` рядом, а не складывать всё в плоский `page_007/`. Это даёт быстрый `O(1)` доступ к листу по ID, не сканируя соседние.

## Глобальный индекс `index.json` (опционально, ускоряет линковку)

Поверх дерева — один файл со всеми листами проекта, чтобы найти лист по `sheet_code` без чтения всех `sheet.json`:

```json
{
  "schema_version": "2.0.0",
  "project_id": "kz-karaganda-congress-hall-2025",
  "by_sheet_code": {
    "АР-5":  "albums/АР/sheets/sh-005/sheet.json",
    "АР-10": "albums/АР/sheets/sh-010/sheet.json"
  },
  "by_mark": {
    "ПР-1": [
      {"sheet_id": "sh-005", "obj_id": "obj-table-01"},
      {"sheet_id": "sh-005", "obj_id": "obj-blueprint-01"}
    ]
  }
}
```

## Минимально необходимый contract (что обязательно, что опционально)

Mandatory: `schema_version`, `id`, `source.pdf_path`, `source.pdf_page_index_0based`, `source.page_size_pt`, `page_class`, `title_block` (если есть штамп), `sbf`, `objects[]`.
Recommended: `bindings[]`, `cross_sheet_refs[]`, `provenance`, `render_dpi`, `bbox_pt` рядом с `bbox_norm`.
Optional: `data_inline` для таблиц, `vector_path` для blueprint, `axes` для plan.

## JSON Schema (фрагмент, основное)

> Полная схема (Draft 2020-12) генерируется в `reports/_workdir/sheet.schema.json` (можно положить позже); ниже — короткая опора:

```json
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "type": "object",
  "required": ["schema_version","id","source","page_class","sbf","objects"],
  "properties": {
    "schema_version": {"type": "string", "pattern": "^2\\..*"},
    "id": {"type": "string"},
    "source": {
      "type": "object",
      "required": ["pdf_path","pdf_page_index_0based","page_size_pt"],
      "properties": {
        "pdf_path": {"type": "string"},
        "pdf_page_index_0based": {"type": "integer", "minimum": 0},
        "page_size_pt": {"type": "array", "items": {"type": "number"}, "minItems": 2, "maxItems": 2}
      }
    },
    "page_class": {"enum": ["cover","toc","general_notes","drawing_sheet","table_sheet","unknown"]},
    "objects": {
      "type": "array",
      "items": {
        "type": "object",
        "required": ["id","type","bbox_norm","in_zone"],
        "properties": {
          "id": {"type": "string"},
          "type": {"enum": ["blueprint","table","note","axis_grid","legend","dim_chain","callout","stamp","header","freeform"]},
          "bbox_norm": {"type": "array", "items": {"type":"number","minimum":0,"maximum":1}, "minItems":4, "maxItems":4},
          "in_zone": {"enum": ["frame_border","side_stamp","header_strip","title_block","revision_strip","aux_panel","notes_panel","content_zone"]},
          "confidence": {"type": "number", "minimum": 0, "maximum": 1}
        }
      }
    }
  }
}
```
