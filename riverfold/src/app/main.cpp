/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file main.cpp Window and start-up. */

#include "game.h"

#include <dbghelp.h>
#include <shellapi.h>
#include <shlobj.h>

static wi::Application _application;

/** Write down where the program stopped, in crash.txt next to it. */
static LONG WINAPI WriteCrash(EXCEPTION_POINTERS *info)
{
	FILE *file = nullptr;
	if (fopen_s(&file, "crash.txt", "w") != 0 || file == nullptr) return EXCEPTION_CONTINUE_SEARCH;
	const HANDLE process = GetCurrentProcess();
	SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
	SymInitialize(process, nullptr, TRUE);
	std::fprintf(file, "exception %08lx\n", info->ExceptionRecord->ExceptionCode);
	CONTEXT context = *info->ContextRecord;
	STACKFRAME64 frame{};
	frame.AddrPC = {context.Rip, 0, AddrModeFlat};
	frame.AddrFrame = {context.Rbp, 0, AddrModeFlat};
	frame.AddrStack = {context.Rsp, 0, AddrModeFlat};
	for (int i = 0; i < 40 && StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, GetCurrentThread(), &frame, &context, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr); i++) {
		alignas(SYMBOL_INFO) char memory[sizeof(SYMBOL_INFO) + 512]{};
		SYMBOL_INFO *symbol = reinterpret_cast<SYMBOL_INFO *>(memory);
		symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
		symbol->MaxNameLen = 511;
		IMAGEHLP_LINE64 line{sizeof(line)};
		DWORD offset = 0;
		const bool named = SymFromAddr(process, frame.AddrPC.Offset, nullptr, symbol);
		const bool has_line = SymGetLineFromAddr64(process, frame.AddrPC.Offset, &offset, &line);
		std::fprintf(file, "%s %s:%lu\n", named ? symbol->Name : "?", has_line ? line.FileName : "", has_line ? line.LineNumber : 0);
	}
	std::fclose(file);
	return EXCEPTION_CONTINUE_SEARCH;
}

static LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	switch (message) {
		case WM_SIZE:
		case WM_DPICHANGED:
			if (_application.is_window_active && LOWORD(lparam) > 0) _application.SetWindow(window);
			return 0;
		case WM_INPUT:
			wi::input::rawinput::ParseMessage(reinterpret_cast<void *>(lparam));
			return 0;
		case WM_CHAR:
			rf::TypeLetter(static_cast<wchar_t>(wparam));
			return 0;
		case WM_KILLFOCUS:
			_application.is_window_active = false;
			return 0;
		case WM_SETFOCUS:
			_application.is_window_active = true;
			return 0;
		case WM_SYSKEYDOWN:
		case WM_SYSKEYUP:
			/* Alt releases snapping, so it must not open the window menu. */
			if (wparam == VK_MENU) return 0;
			break;
		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		default: break;
	}
	return DefWindowProcW(window, message, wparam, lparam);
}

/** Windows can protect Documents from new programs, and Saved Games is meant for this. */
static std::filesystem::path SaveFolder()
{
	PWSTR path = nullptr;
	std::filesystem::path folder = ".";
	if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_SavedGames, 0, nullptr, &path))) folder = path;
	CoTaskMemFree(path);
	return folder;
}

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR command_line, int show)
{
	/* Shaders are next to the program, wherever it is started from. */
	wchar_t program[MAX_PATH];
	GetModuleFileNameW(nullptr, program, MAX_PATH);
	const std::filesystem::path program_folder = std::filesystem::path(program).parent_path();
	std::filesystem::path report_folder;
	std::string part;
	int argc = 0;
	LPWSTR *argv = CommandLineToArgvW(command_line, &argc);
	for (int i = 0; i + 2 < argc; i++) {
		if (std::wstring_view(argv[i]) != L"playthrough") continue;
		part = std::filesystem::path(argv[i + 1]).string();
		report_folder = std::filesystem::absolute(argv[i + 2]);
	}
	LocalFree(argv);
	std::filesystem::current_path(program_folder);
	SetUnhandledExceptionFilter(WriteCrash);

	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	wi::arguments::Parse(command_line);
	wi::renderer::SetShaderPath((program_folder / "shaders").generic_string() + "/");
	wi::renderer::SetShaderSourcePath(RIVERFOLD_SHADER_SOURCE);

	WNDCLASSEXW window_class{sizeof(WNDCLASSEXW)};
	window_class.style = CS_HREDRAW | CS_VREDRAW;
	window_class.lpfnWndProc = WindowProcedure;
	window_class.hInstance = instance;
	window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);
	window_class.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
	window_class.lpszClassName = L"Riverfold";
	RegisterClassExW(&window_class);

	const bool testing = !report_folder.empty();
	RECT area{0, 0, testing ? 2560 : 1600, testing ? 1440 : 900};
	const DWORD style = testing ? WS_POPUP : WS_OVERLAPPEDWINDOW;
	AdjustWindowRect(&area, style, FALSE);
	HWND window = CreateWindowW(window_class.lpszClassName, L"Riverfold", style, testing ? 0 : CW_USEDEFAULT, 0, area.right - area.left, area.bottom - area.top, nullptr, nullptr, instance, nullptr);

	_application.allow_hdr = false;
	_application.SetWindow(window);
	_application.infoDisplay.active = false;
	ShowWindow(window, testing ? SW_SHOWNOACTIVATE : (show == SW_SHOWDEFAULT ? SW_SHOWMAXIMIZED : show));

	/* The engine loads its shaders in the background. The game starts when that is done. */
	_application.Initialize();
	wi::initializer::WaitForInitializationsToFinish();

	bool failed = false;
	rf::Game game(testing ? report_folder / "saves" : SaveFolder() / "Riverfold", testing ? (part == "towns" || part == "houses" || part == "buses" || part == "windows" || part == "crossing" || part == "host" || part == "guest") ? rf::MapSize{4, 4} : rf::MapSize{} : rf::MapSize{rf::DEFAULT_MAP_SIZE, rf::DEFAULT_MAP_SIZE}, !testing || (part == "towns" || part == "houses" || part == "buses" || part == "windows" || part == "crossing" || part == "host" || part == "guest"));
	game.init(_application.canvas);
	game.Load();
	if (testing) game.script = rf::MakePlaythrough(game, _application, part, report_folder, failed);
	_application.ActivatePath(&game);

	MSG message{};
	while (message.message != WM_QUIT) {
		if (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE)) {
			TranslateMessage(&message);
			DispatchMessage(&message);
			continue;
		}
		if (testing) _application.is_window_active = true;
		_application.Run();
		if (testing && !game.script) DestroyWindow(window);
	}
	wi::graphics::GetDevice()->WaitForGPU();
	wi::jobsystem::ShutDown();
	return failed ? 1 : static_cast<int>(message.wParam);
}
