#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include <stdio.h>
#include <stdlib.h>

#define ARENA_IMPLEMENTATION
#include "arena.h"
#define EFFECTS_IMPLEMENTATION
#include "effects.h"
#include "utils.c"

#pragma comment(lib, "User32.lib")
#pragma comment(lib, "gdi32.lib")


#define global static
#define START_HOTKEY_ID 1
#define CLOSE_HOTKEY_ID 2

// ==============================================
//                   structs
// ==============================================

typedef struct {
	i32 width;
	i32 height;
	i32 x;
	i32 y;
} Screen_dimension;

typedef struct {
	HWND		   handle;
	u8*			   current_pixel_buffer;
	u8*			   original_pixel_buffer;
	u32 		   stride;
	u32 		   image_size;
	BITMAPINFO	   bitmap_info;
} Overlay;

// WAD : Window Associated Data
typedef struct {
	Screen_dimension  screen;
    Overlay           overlay;
} WAD;

// ==============================================
//                   globals
// ==============================================

u32 start_x = 0;
u32 start_y = 0;
u32 curr_x	= 0;
u32 curr_y	= 0;

u32 top_x	 = 0;
u32 top_y	 = 0;
u32 bottom_x = 0;
u32 bottom_y = 0;

u8	left_mouse_button_down = 0;
u8	count				   = 0;

RECT rect;

// ==============================================
//                  functions
// ==============================================

WAD* init_window_associated_data(Arena* arena){

	WAD* wad = (WAD*)arena_push_type(arena, WAD);

	wad->screen.width	= GetSystemMetrics(SM_CXSCREEN);
	wad->screen.height	= GetSystemMetrics(SM_CYSCREEN);
	wad->screen.x		= GetSystemMetrics(SM_XVIRTUALSCREEN);
	wad->screen.y		= GetSystemMetrics(SM_YVIRTUALSCREEN);

	wad->overlay.bitmap_info.bmiHeader.biSize		 = sizeof(BITMAPINFOHEADER);
	wad->overlay.bitmap_info.bmiHeader.biWidth		 = wad->screen.width;
	wad->overlay.bitmap_info.bmiHeader.biHeight		 = -wad->screen.height; // Top-down image
	wad->overlay.bitmap_info.bmiHeader.biPlanes		 = 1;
	wad->overlay.bitmap_info.bmiHeader.biBitCount	 = 32;
	wad->overlay.bitmap_info.bmiHeader.biCompression = BI_RGB;

	wad->overlay.stride							   = wad->screen.width * 4;
	wad->overlay.image_size						   = wad->overlay.stride * (DWORD)wad->screen.height;
	wad->overlay.bitmap_info.bmiHeader.biSizeImage = wad->overlay.image_size;

	return wad;
}


HWND create_overlay(HINSTANCE hInstance, WAD* wad){

	HWND overlay = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW,
            L"ai_overlay_class", L"ai_overlay",
            WS_POPUP,
            wad->screen.x, wad->screen.y,
            wad->screen.width, wad->screen.height,
            NULL, NULL, hInstance, NULL);

    return overlay;
}

void display_buffer(HWND window, WAD* wad, u8* pixel_buffer){
	PAINTSTRUCT ps;
	HDC			hdc = BeginPaint(window, &ps);

	if (pixel_buffer != NULL) {

		StretchDIBits(hdc, 0, 0, wad->screen.width, wad->screen.height, // Destination
					  0, 0, wad->screen.width, wad->screen.height,		// Source
					  pixel_buffer, &wad->overlay.bitmap_info, DIB_RGB_COLORS, SRCCOPY);
	}

	EndPaint(window, &ps);
}

void reset_current_pixel_buffer(u8* original_buffer, u8* current_buffer, u32 stride, u32 top_x, u32 top_y, u32 bottom_x, u32 bottom_y){
    if (!original_buffer || !current_buffer) {
        fprintf(stderr, "[ERROR] : Invalid, pixel pointer: %p, %p\n", original_buffer, current_buffer);
        return;
    }

    u32 size_to_copy = (bottom_x - top_x + 1) * 4;

 	for (u32 y = top_y; y <= bottom_y; y++) {
        u32 offset = y * stride + top_x * 4;

        memcpy(current_buffer + offset, original_buffer + offset, size_to_copy);
    }
}

LRESULT CALLBACK overlay_callback(HWND window, UINT msg, WPARAM wparam, LPARAM lparam){

	WAD* wad = (WAD*)GetWindowLongPtrW(window, GWLP_USERDATA);

	switch (msg) {
		case WM_PAINT: {
            
            if (left_mouse_button_down){
                display_buffer(window, wad, wad->overlay.current_pixel_buffer);
            } else {
                display_buffer(window, wad, wad->overlay.original_pixel_buffer);
            }

			return 0;
		}
		case WM_KEYDOWN: {
			if (wparam == VK_ESCAPE) {
				ShowWindow(wad->overlay.handle, SW_HIDE);
			}
            return 0;
		} break;

        case WM_LBUTTONDOWN: {
			left_mouse_button_down = 1;
			start_x				   = (u32)(lparam & ((1ull << 16) - 1));
			start_y				   = (u32)(lparam >> 16);

			curr_x = start_x;
			curr_y = start_y;

			top_x	 = start_x;
			top_y	 = start_y;
			bottom_x = curr_x;
			bottom_y = curr_y;

			count  = 0;

			return 1;
        } break;

        case WM_MOUSEMOVE: {
            if ((wparam & MK_LBUTTON) && !(count++ & 0b00000011)){
                reset_current_pixel_buffer(wad->overlay.original_pixel_buffer, wad->overlay.current_pixel_buffer, wad->overlay.stride, top_x, top_y, bottom_x, bottom_y);
				InvalidateRect(wad->overlay.handle, &rect, FALSE);

				curr_x = (u32)(lparam & ((1ull << 16) - 1));
				curr_y = (u32)(lparam >> 16);

				top_x	 = min(start_x, curr_x);
				top_y	 = min(start_y, curr_y);
				bottom_x = max(start_x, curr_x);
				bottom_y = max(start_y, curr_y);

				rect.left	= top_x;
				rect.top	= top_y;
				rect.right	= bottom_x + 1;
				rect.bottom = bottom_y + 1;

				rect_bright_effect(wad->overlay.original_pixel_buffer, wad->overlay.current_pixel_buffer, wad->overlay.stride, top_x, top_y, bottom_x, bottom_y, 2.7f);
				InvalidateRect(wad->overlay.handle, &rect, FALSE);
			}

            return 0;
        } break;

		case WM_LBUTTONUP: {
            reset_current_pixel_buffer(wad->overlay.original_pixel_buffer, wad->overlay.current_pixel_buffer, wad->overlay.stride, top_x, top_y, bottom_x, bottom_y);
		
            left_mouse_button_down = 0;
			start_x				   = 0;
			start_y				   = 0;
			curr_x				   = 0;
			curr_y				   = 0;
			count				   = 0;
			top_x				   = 0; 
			top_y				   = 0; 
			bottom_x			   = 0; 
			bottom_y			   = 0; 

			InvalidateRect(wad->overlay.handle, NULL, FALSE);

			return 0;
		} break;

		case WM_CLOSE: {
			DestroyWindow(window);
            return 0;
		} break;

		case WM_DESTROY: {
			PostQuitMessage(0);
            return 0;
		} break;

		default: 
            return DefWindowProcW(window, msg, wparam, lparam);
	}
}

u32 capture_entire_screen(Arena* arena, WAD* wad, HDC screen_dc, HDC overlay_dc, HDC memory_dc, HBITMAP bitmap, u8** pixels_1, u8** pixels_2){
    if (!screen_dc || !overlay_dc || !memory_dc || !bitmap){
        fprintf(stderr, "[ERROR] : Argument(s) is/are invalid\n");
        return 0; 
	}

    HBITMAP old_bitmap = SelectObject(memory_dc, bitmap);
    
    if (!BitBlt(memory_dc, 0, 0, wad->screen.width, wad->screen.height, screen_dc, 0, 0, SRCCOPY | CAPTUREBLT)){
        fprintf(stderr, "[ERROR] : BitBlit failed : %lu\n", GetLastError());
        SelectObject(memory_dc, old_bitmap);
        return 0;
    }
    
    SelectObject(memory_dc, old_bitmap);
	
    if (((*pixels_1) == NULL) && (*(pixels_2) == NULL)){
        *pixels_1 = arena_push_array(arena, char, 2 * wad->overlay.bitmap_info.bmiHeader.biSizeImage);
        *pixels_2 = *pixels_1 + wad->overlay.bitmap_info.bmiHeader.biSizeImage;
    }
    
    u32 lines = GetDIBits(screen_dc, bitmap, 0, (UINT)wad->screen.height, *pixels_1, &wad->overlay.bitmap_info, DIB_RGB_COLORS);
    memcpy(*pixels_2, *pixels_1, wad->overlay.bitmap_info.bmiHeader.biSizeImage);

    if (lines != wad->screen.height){
        fprintf(stderr, "[ERROR] : GetDIBits failed: %lu\n", GetLastError());
        return 0;
    }
    return 1; 
}


int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nShowCmd){
    (void)hPrevInstance;
    (void)lpCmdLine;
    (void)nShowCmd;

    summonConsole();
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);


    Arena* arena = arena_alloc(GB(1));
	WAD*   wad	 = (WAD*)init_window_associated_data(arena);

	WNDCLASSW wc     = {0};
    wc.lpfnWndProc   = overlay_callback;
    wc.hInstance     = hInstance;
    wc.lpszClassName = L"ai_overlay_class";
    wc.hCursor       = LoadCursorW(NULL, IDC_CROSS);

    if(!RegisterClassW(&wc)){
        MessageBoxW(NULL, L"Failed to register window class", L"ERROR", MB_OK | MB_ICONERROR);
        exit(1);
    }

	if (!RegisterHotKey(NULL, START_HOTKEY_ID, MOD_ALT | MOD_CONTROL | MOD_NOREPEAT, VK_RETURN) ||
		!RegisterHotKey(NULL, CLOSE_HOTKEY_ID, MOD_CONTROL | MOD_NOREPEAT, 'Q')) 
    {
		MessageBoxW(NULL, L"Failed to register start hotkey", L"ERROR", MB_OK | MB_ICONERROR);
		exit(1);
	}


	HDC		screen_dc  = GetDC(0);
	HDC		memory_dc  = CreateCompatibleDC(screen_dc);
    HBITMAP bitmap	   = CreateCompatibleBitmap(screen_dc, wad->screen.width, wad->screen.height);

	HDC overlay_dc;


	wad->overlay.handle  = create_overlay(hInstance, wad);
	SetWindowLongPtrW(wad->overlay.handle, GWLP_USERDATA, (LONG_PTR)wad);
	SetLayeredWindowAttributes(wad->overlay.handle, 0, 255, LWA_ALPHA);
	overlay_dc = GetDC(wad->overlay.handle);




	MSG msg = {0};
    while(GetMessageW(&msg, NULL, 0, 0)){
        
        if(msg.message == WM_HOTKEY){
            if(msg.wParam == START_HOTKEY_ID){

                if(!capture_entire_screen(arena, wad, screen_dc, overlay_dc, memory_dc, bitmap, &wad->overlay.original_pixel_buffer, &wad->overlay.current_pixel_buffer)){
                    fprintf(stderr, "[ERROR] : Unable to capture screen\n");
                    exit(1);
                }
				if (!rect_shadow_effect(wad->overlay.original_pixel_buffer, wad->overlay.stride, 0, 0, wad->screen.width - 1, wad->screen.height - 1, 0.6f) ||
					!rect_shadow_effect(wad->overlay.current_pixel_buffer, wad->overlay.stride, 0, 0, wad->screen.width - 1, wad->screen.height - 1, 0.6f))
			    {
                    fprintf(stderr, "[ERROR] : Unable to apply shadow effect\n");
                }

				ShowWindow(wad->overlay.handle, SW_SHOW);
				InvalidateRect(wad->overlay.handle, NULL, FALSE);
			}
            else if(msg.wParam == CLOSE_HOTKEY_ID){
                if(wad->overlay.handle != NULL)
    				PostMessage(wad->overlay.handle, WM_CLOSE, 0, 0);
                else
                    PostQuitMessage(0); // if overlay creation failed 
			}
        }else{
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

	UnregisterHotKey(NULL, START_HOTKEY_ID);
	UnregisterHotKey(NULL, CLOSE_HOTKEY_ID);

	return 0;
}
