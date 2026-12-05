#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arena.h"
#include "priority_pool.h"

#define ID_SIZE_INPUT      201
#define ID_ALIGN_INPUT     202
#define ID_PRIORITY_INPUT  203

#define ID_ARENA_ALLOC     301
#define ID_SAVE_MARK       302
#define ID_REWIND          303
#define ID_RESET           304
#define ID_BAD_ALIGNMENT  305

#define ID_POOL_ALLOC      401
#define ID_POOL_FREE       402

#define MAX_POOL_ALLOCS 64

static Arena arena;
static PriorityPool pool;
static ArenaMark saved_mark;
static int mark_is_valid = 0;

static void *pool_allocations[MAX_POOL_ALLOCS];
static size_t pool_allocation_count = 0;

static HWND size_input;
static HWND align_input;
static HWND priority_input;
static HWND status_box;

static HBRUSH background_brush;
static HBRUSH edit_brush;

static int read_positive_number(HWND input, size_t *result) {
    char text[64];
    GetWindowTextA(input, text, sizeof(text));

    char *start = text;
    while (isspace((unsigned char)*start)) {
        start++;
    }

    if (*start == '\0' || *start == '-') {
        return 0;
    }

    errno = 0;
    char *end = NULL;
    unsigned long long number = strtoull(start, &end, 10);

    if (errno == ERANGE || end == start) {
        return 0;
    }

    while (isspace((unsigned char)*end)) {
        end++;
    }

    if (*end != '\0' ||
        number == 0 ||
        number > (unsigned long long)SIZE_MAX) {
        return 0;
    }

    *result = (size_t)number;
    return 1;
}

static void refresh_status(const char *message) {
    char text[700];

    size_t low_available = priority_pool_available(&pool, 3);
    size_t medium_available =
        priority_pool_available(&pool, 7) - low_available;
    size_t high_available =
        priority_pool_available(&pool, 10) -
        priority_pool_available(&pool, 7);

    snprintf(
        text,
        sizeof(text),
        "%s\r\n"
        "Arena: %zu / %zu bytes used     |     %zu bytes free\r\n"
        "Priority pool free blocks: Low %zu     Medium %zu     High %zu",
        message,
        arena_used(&arena),
        arena.capacity,
        arena_remaining(&arena),
        low_available,
        medium_available,
        high_available
    );

    SetWindowTextA(status_box, text);
}

static HWND create_label(
    HWND parent,
    const char *text,
    int x,
    int y,
    int width,
    int height
) {
    return CreateWindowA(
        "STATIC",
        text,
        WS_CHILD | WS_VISIBLE,
        x, y, width, height,
        parent,
        NULL,
        GetModuleHandleA(NULL),
        NULL
    );
}

static HWND create_input(
    HWND parent,
    const char *initial_text,
    int id,
    int x,
    int y,
    int width
) {
    return CreateWindowExA(
        WS_EX_CLIENTEDGE,
        "EDIT",
        initial_text,
        WS_CHILD | WS_VISIBLE | ES_NUMBER | ES_AUTOHSCROLL,
        x, y, width, 28,
        parent,
        (HMENU)(INT_PTR)id,
        GetModuleHandleA(NULL),
        NULL
    );
}

static HWND create_button(
    HWND parent,
    const char *text,
    int id,
    int x,
    int y,
    int width
) {
    return CreateWindowA(
        "BUTTON",
        text,
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        x, y, width, 36,
        parent,
        (HMENU)(INT_PTR)id,
        GetModuleHandleA(NULL),
        NULL
    );
}

static void draw_header(HDC dc) {
    RECT header = {0, 0, 880, 92};
    HBRUSH brush = CreateSolidBrush(RGB(29, 43, 65));
    FillRect(dc, &header, brush);
    DeleteObject(brush);

    RECT accent = {0, 88, 880, 92};
    brush = CreateSolidBrush(RGB(30, 154, 130));
    FillRect(dc, &accent, brush);
    DeleteObject(brush);

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(246, 248, 252));

    HFONT title_font = CreateFontA(
        24, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI"
    );

    HFONT old_font = (HFONT)SelectObject(dc, title_font);
    TextOutA(dc, 28, 18, "Arena Allocator", 15);

    SelectObject(dc, old_font);
    DeleteObject(title_font);

    SetTextColor(dc, RGB(195, 208, 225));
    TextOutA(dc, 29, 55, "Memory allocation and priority pool", 34);
}

static void draw_panel(
    HDC dc,
    int top,
    int bottom,
    const char *title
) {
    RECT panel = {24, top, 836, bottom};
    HBRUSH brush = CreateSolidBrush(RGB(255, 255, 255));
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(220, 226, 235));

    HBRUSH old_brush = (HBRUSH)SelectObject(dc, brush);
    HPEN old_pen = (HPEN)SelectObject(dc, pen);

    RoundRect(dc, panel.left, panel.top, panel.right, panel.bottom, 12, 12);

    SelectObject(dc, old_brush);
    SelectObject(dc, old_pen);
    DeleteObject(brush);
    DeleteObject(pen);

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(42, 57, 78));

    HFONT font = CreateFontA(
        12, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI"
    );

    HFONT old_font = (HFONT)SelectObject(dc, font);
    TextOutA(dc, 42, top + 12, title, (int)strlen(title));

    SelectObject(dc, old_font);
    DeleteObject(font);
}

static LRESULT CALLBACK window_proc(
    HWND window,
    UINT message,
    WPARAM w_param,
    LPARAM l_param
) {
    switch (message) {
        case WM_CREATE:
            background_brush = CreateSolidBrush(RGB(241, 245, 249));
            edit_brush = CreateSolidBrush(RGB(255, 255, 255));

            if (!arena_init(&arena, 1024)) {
                MessageBoxA(window, "Could not initialize the arena.",
                            "Error", MB_OK | MB_ICONERROR);
                return -1;
            }

            if (!priority_pool_init(&pool, 64, 4, 4, 4)) {
                arena_destroy(&arena);
                MessageBoxA(window, "Could not initialize the priority pool.",
                            "Error", MB_OK | MB_ICONERROR);
                return -1;
            }

            create_label(window, "Size in bytes", 44, 145, 120, 22);
            size_input = create_input(
                window, "16", ID_SIZE_INPUT, 44, 170, 150
            );

            create_label(window, "Alignment", 230, 145, 120, 22);
            align_input = create_input(
                window, "8", ID_ALIGN_INPUT, 230, 170, 120
            );

            create_label(window, "Priority (1-10)", 390, 145, 150, 22);
            priority_input = create_input(
                window, "8", ID_PRIORITY_INPUT, 390, 170, 120
            );

            create_button(
                window, "Allocate", ID_ARENA_ALLOC, 44, 247, 130
            );
            create_button(
                window, "Save mark", ID_SAVE_MARK, 190, 247, 130
            );
            create_button(
                window, "Rewind", ID_REWIND, 336, 247, 130
            );
            create_button(
                window, "Reset arena", ID_RESET, 482, 247, 130
            );
            create_button(
                window, "Test bad alignment",
                ID_BAD_ALIGNMENT, 628, 247, 170
            );

            create_button(
                window, "Allocate by priority",
                ID_POOL_ALLOC, 44, 337, 190
            );
            create_button(
                window, "Free last pool block",
                ID_POOL_FREE, 250, 337, 190
            );

            status_box = CreateWindowExA(
                WS_EX_CLIENTEDGE,
                "EDIT",
                "",
                WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY |
                    WS_VSCROLL | ES_AUTOVSCROLL,
                44, 427, 754, 95,
                window,
                NULL,
                GetModuleHandleA(NULL),
                NULL
            );

            refresh_status("Ready. Enter values and choose an operation.");
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT paint;
            HDC dc = BeginPaint(window, &paint);

            RECT client;
            GetClientRect(window, &client);
            FillRect(dc, &client, background_brush);

            draw_header(dc);
            draw_panel(dc, 122, 216, "ALLOCATION INPUTS");
            draw_panel(dc, 225, 300, "ARENA");
            draw_panel(dc, 315, 390, "PRIORITY POOL");
            draw_panel(dc, 405, 535, "STATUS");

            EndPaint(window, &paint);
            return 0;
        }

        case WM_CTLCOLORSTATIC: {
            HDC dc = (HDC)w_param;
            SetTextColor(dc, RGB(52, 66, 87));
            SetBkMode(dc, TRANSPARENT);
            return (LRESULT)background_brush;
        }

        case WM_CTLCOLOREDIT: {
            HDC dc = (HDC)w_param;
            SetTextColor(dc, RGB(35, 48, 67));
            SetBkColor(dc, RGB(255, 255, 255));
            return (LRESULT)edit_brush;
        }

        case WM_DRAWITEM: {
            DRAWITEMSTRUCT *item = (DRAWITEMSTRUCT *)l_param;
            COLORREF color = RGB(55, 82, 121);

            if (item->CtlID == ID_ARENA_ALLOC ||
                item->CtlID == ID_POOL_ALLOC) {
                color = RGB(25, 143, 120);
            } else if (item->CtlID == ID_RESET ||
                       item->CtlID == ID_BAD_ALIGNMENT ||
                       item->CtlID == ID_POOL_FREE) {
                color = RGB(95, 109, 130);
            }

            HBRUSH brush = CreateSolidBrush(color);
            FillRect(item->hDC, &item->rcItem, brush);
            DeleteObject(brush);

            SetBkMode(item->hDC, TRANSPARENT);
            SetTextColor(item->hDC, RGB(255, 255, 255));

            HFONT font = CreateFontA(
                11, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI"
            );

            HFONT old_font = (HFONT)SelectObject(item->hDC, font);

            char text[128];
            GetWindowTextA(item->hwndItem, text, sizeof(text));

            RECT text_rect = item->rcItem;
            DrawTextA(
                item->hDC, text, -1, &text_rect,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE
            );

            SelectObject(item->hDC, old_font);
            DeleteObject(font);
            return TRUE;
        }

        case WM_COMMAND: {
            int id = LOWORD(w_param);
            char message_text[220];

            if (id == ID_ARENA_ALLOC) {
                size_t size;
                size_t alignment;

                if (!read_positive_number(size_input, &size) ||
                    !read_positive_number(align_input, &alignment)) {
                    refresh_status("Enter a positive size and alignment.");
                } else if (arena_alloc(&arena, size, alignment) == NULL) {
                    refresh_status(
                        "Allocation failed. Check capacity and use a "
                        "power-of-two alignment: 1, 2, 4, 8, or 16."
                    );
                } else {
                    snprintf(
                        message_text,
                        sizeof(message_text),
                        "Arena allocated %zu bytes with alignment %zu.",
                        size,
                        alignment
                    );
                    refresh_status(message_text);
                }

                return 0;
            }

            if (id == ID_SAVE_MARK) {
                saved_mark = arena_mark(&arena);
                mark_is_valid = 1;
                refresh_status("Saved a mark at the current arena position.");
                return 0;
            }

            if (id == ID_REWIND) {
                if (!mark_is_valid) {
                    refresh_status("Save a mark before using Rewind.");
                } else if (arena_rewind(&arena, saved_mark)) {
                    refresh_status("Rewind succeeded.");
                } else {
                    refresh_status("Rewind failed for this mark.");
                }

                return 0;
            }

            if (id == ID_RESET) {
                arena_reset(&arena);
                mark_is_valid = 0;
                refresh_status("Arena reset. Its memory is ready to reuse.");
                return 0;
            }

            if (id == ID_BAD_ALIGNMENT) {
                void *memory = arena_alloc(&arena, 8, 3);

                refresh_status(
                    memory == NULL
                    ? "Invalid alignment was correctly rejected."
                    : "Unexpected: invalid alignment was accepted."
                );
                return 0;
            }

            if (id == ID_POOL_ALLOC) {
                size_t priority;

                if (!read_positive_number(priority_input, &priority) ||
                    priority > 10) {
                    refresh_status("Enter a priority from 1 to 10.");
                    return 0;
                }

                if (pool_allocation_count >= MAX_POOL_ALLOCS) {
                    refresh_status("Free a pool block before allocating more.");
                    return 0;
                }

                void *block =
                    priority_pool_alloc(&pool, (int)priority);

                if (block == NULL) {
                    refresh_status("No block is available for this priority.");
                } else {
                    pool_allocations[pool_allocation_count++] = block;
                    snprintf(
                        message_text,
                        sizeof(message_text),
                        "Allocated a priority-pool block at priority %zu.",
                        priority
                    );
                    refresh_status(message_text);
                }

                return 0;
            }

            if (id == ID_POOL_FREE) {
                if (pool_allocation_count == 0) {
                    refresh_status("There is no pool block to free.");
                } else {
                    void *block =
                        pool_allocations[--pool_allocation_count];

                    if (priority_pool_free(&pool, block)) {
                        refresh_status("Freed the most recent pool block.");
                    } else {
                        refresh_status("Could not free the pool block.");
                    }
                }

                return 0;
            }

            return 0;
        }

        case WM_DESTROY:
            arena_destroy(&arena);
            priority_pool_destroy(&pool);

            if (background_brush != NULL) {
                DeleteObject(background_brush);
            }
            if (edit_brush != NULL) {
                DeleteObject(edit_brush);
            }

            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcA(window, message, w_param, l_param);
}

int WINAPI WinMain(
    HINSTANCE instance,
    HINSTANCE previous_instance,
    LPSTR command_line,
    int show_command
) {
    (void)previous_instance;
    (void)command_line;

    const char class_name[] = "ArenaAllocatorWindow";

    WNDCLASSA window_class = {0};
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursor(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    window_class.lpszClassName = class_name;

    if (!RegisterClassA(&window_class)) {
        MessageBoxA(NULL, "Could not register the window.",
                    "Error", MB_OK | MB_ICONERROR);
        return 1;
    }

    HWND window = CreateWindowExA(
        0,
        class_name,
        "Arena Allocator",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        900, 610,
        NULL, NULL, instance, NULL
    );

    if (window == NULL) {
        MessageBoxA(NULL, "Could not create the window.",
                    "Error", MB_OK | MB_ICONERROR);
        return 1;
    }

    ShowWindow(window, show_command);
    UpdateWindow(window);

    MSG message;
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }

    return (int)message.wParam;
}