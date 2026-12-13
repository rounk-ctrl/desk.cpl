/* ---------------------------------------------------------
* BackgroundPage.cpp
*
* Responsible for the "Desktop" tab
*
------------------------------------------------------------*/

#include "pch.h"
#include "BackgroundPage.h"
#include "desk.h"
#include "helper.h"
#include "wndprvw.h"
#include "DeskIcons.h"

using namespace Microsoft::WRL;
using namespace Microsoft::WRL::Details;

std::vector<LPWSTR> carouselWallpapers;
const COMDLG_FILTERSPEC file_types[] = {
	{L"All Picture Files (*.bmp;*.gif;*.jpg;*.jpeg;*.dib;*.png)",
	L"*.bmp;*.gif;*.jpg;*.jpeg;*.dib;*.png"},
};

struct SlideshowThreadData {
	HWND wnd;
	IUnknown* iTheme;
};

void SlideshowWorkerThread(void* lpParam)
{
	SlideshowThreadData* data = (SlideshowThreadData*)lpParam;
	CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

	ComPtr<IDesktopWallpaper> deskWall;
	CoCreateInstance(CLSID_DesktopWallpaper, NULL, CLSCTX_ALL, IID_PPV_ARGS(&deskWall));

	BOOL isEn = 0;
	auto themeClass = std::make_unique<::CTheme>(data->iTheme);
	themeClass->IsSlideshowEnabled(&isEn);

	DESKTOP_SLIDESHOW_STATE state;
	deskWall->GetStatus(&state);

	if (isEn || state == DESKTOP_SLIDESHOW_STATE::DSS_SLIDESHOW)
	{
		PostMessage(data->wnd, WM_SLIDESHOW_BEGIN, 0, 0);
		LPWSTR path = { 0 };

		if (themeSelected)
		{
			// fix this: this pathway only reads single file if i add multiple files from different folders
			ComPtr<ISlideshowSettings> st;
			themeClass->get_SlideshowSettings(&st);
			ComPtr<IWallpaperCollection> wlp;
			st->GetAllMatchingWallpapers(&wlp);
			int count = wlp->GetCount();

			for (int i = 0; i < count; i++)
			{
				wlp->GetWallpaperAt(i, &path);
				PostMessage(data->wnd, WM_ADD_SLIDESHOW_ITEMS, 0, (LPARAM)path);
			}
		}
		else
		{
			DWORD count;
			ComPtr<IShellItemArray> pArray;
			HRESULT hr = deskWall->GetSlideshow(&pArray);
			pArray->GetCount(&count);

			for (int i = 0; i < count; i++)
			{
				ComPtr<IShellItem> item;
				if (SUCCEEDED(pArray->GetItemAt(i, &item)))
				{
					SFGAOF sfgao = 0;
					if (SUCCEEDED(item->GetAttributes(SFGAO_FOLDER, &sfgao)) && (sfgao & SFGAO_FOLDER))
					{
						CComPtr<IEnumShellItems> spEnum;
						if (SUCCEEDED(item->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&spEnum))))
						{
							CComPtr<IShellItem> spChild;
							while (spEnum->Next(1, &spChild, nullptr) == S_OK)
							{
								SFGAOF childAttrs = 0;
								if (SUCCEEDED(spChild->GetAttributes(SFGAO_FOLDER | SFGAO_HIDDEN, &childAttrs)) && !childAttrs)
								{
									PWSTR childPath = nullptr;
									if (SUCCEEDED(spChild->GetDisplayName(SIGDN_FILESYSPATH, &childPath)))
									{
										PostMessage(data->wnd, WM_ADD_SLIDESHOW_ITEMS, 0, (LPARAM)childPath);
									}
								}
								spChild.Release();
							}
						}
					}
					else if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
					{
						PostMessage(data->wnd, WM_ADD_SLIDESHOW_ITEMS, 0, (LPARAM)path);
					}
				}
			}
		}
		PostMessage(data->wnd, WM_SLIDESHOW_END, 0, 0);
	}
	CoUninitialize();
}

BOOL CBackgroundDlgProc::OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
	hListView = GetDlgItem(30048);
	hBackPreview = GetDlgItem(30053);
	hPosCombobox = GetDlgItem(30051);
	backPreviewSize = GetClientSIZE(hBackPreview);
	selCount = 0;
	fWallpaperApply = FALSE;
	selectedTheme->fSlideshowSelection = selectedTheme->wallpaperType == WT_SLIDESHOW;

	m_btnColor.SubclassWindow(GetDlgItem(30054));

	if (!currentITheme)
	{
		int cur;
		pThemeManager->GetCurrentTheme(&cur);
		pThemeManager->GetTheme(cur, &currentITheme);
	}

	RECT rect;
	::GetClientRect(hListView, &rect);
	AddColumn(hListView, rect.right - rect.left - 30);

	WCHAR szText[20];
	LoadString(g_hThemeUI, 2022, szText, ARRAYSIZE(szText));

	AddItem(hListView, 0, szText);
	HICON barrierico = LoadIcon(LoadLibraryEx(L"imageres.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_AS_DATAFILE), MAKEINTRESOURCE(1027));
	ImageList_AddIcon(hml, barrierico);
	ListView_SetImageList(hListView, hml, LVSIL_SMALL);
	DestroyIcon(barrierico);

	WCHAR wallpaperdir[MAX_PATH];
	WCHAR windowswaldir[MAX_PATH];
	ExpandEnvironmentStrings(L"%windir%\\Web\\Wallpaper", wallpaperdir, MAX_PATH);
	ExpandEnvironmentStrings(L"%windir%", windowswaldir, MAX_PATH);

	std::vector<LPWSTR> wallpapers;
	LPCWSTR extensions[] = { L".jpg",  L".png", L".bmp", L".jpeg", L".dib", L".gif" };

	// this basically combines wallpaperdir and windowswaldir
	EnumDir(wallpaperdir, extensions, ARRAYSIZE(extensions), wallpapers, TRUE);
	EnumDir(windowswaldir, extensions, ARRAYSIZE(extensions), wallpapers, FALSE);

	// this basically alphabetically sorts the wallpaper file names, for example if you have
	// a few files in windir and a few in web it will put windir files at the end and the web files on top
	// this basically fixes that issue and makes it like how it was in windows xp
	std::sort(wallpapers.begin(), wallpapers.end(), [](LPWSTR a, LPWSTR b) {
		LPCWSTR fileA = PathFindFileNameW(a);
		LPCWSTR fileB = PathFindFileNameW(b);
		int cmpResult = StrCmpLogicalW(fileA, fileB);
		return cmpResult < 0;
		});

	// start with k=1, k=0 is (none)
	int k = 1;
	for (auto path : wallpapers)
	{
		AddItem(hListView, k++, path);
	}

	HINSTANCE hThemeCpl = LoadLibraryEx(L"themecpl.dll", 0, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_SEARCH_SYSTEM32);

	// combobox with positions of wallpaper
	for (int i = 0; i < 6; i++)
	{
		// cool ms
		if (i == 3) i = 4;
		else if (i == 4) i = 3;

		WCHAR string[10];
		LoadString(hThemeCpl, 500 + (8 - i), string, 10);
		ComboBox_AddString(hPosCombobox, string);

		if (i == 4) i = 3;
		else if (i == 3) i = 4;
	}
	FreeLibrary(hThemeCpl);

	DESKTOP_WALLPAPER_POSITION pos;
	pDesktopWallpaper->GetPosition(&pos);
	ComboBox_SetCurSel(hPosCombobox, pos);

	if (selectedTheme->newColor == NULL)
	{
		WCHAR ws[MAX_PATH] = { 0 };
		SystemParametersInfo(SPI_GETDESKWALLPAPER, MAX_PATH, ws, 0);

		selectedTheme->wallpaperType = WT_PICTURE;
		selectedTheme->wallpaperPath = ws;

		selectedTheme->useDesktopColor = true;
		selectedTheme->newColor = 0xB0000000;
	}

	fInit = TRUE;
	AddMissingWallpapers();
	SelectCurrentWallpaper();

	_UpdateButtonBmp();
	return 0;
}

BOOL CBackgroundDlgProc::OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
	pWndPreview = nullptr;
	return 0;
}

BOOL CBackgroundDlgProc::OnBgSizeChange(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	selectedTheme->posChanged = ComboBox_GetCurSel(hPosCombobox);
	_UpdatePreview(UPDATE_WALLPAPER);

	SetModified(TRUE);
	return 0;
}

BOOL CBackgroundDlgProc::OnBrowse(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	LPWSTR path = NULL;

	IFileDialog* pfd;
	HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pfd));
	if (SUCCEEDED(hr))
	{
		// get options
		DWORD dwFlags;
		hr = pfd->GetOptions(&dwFlags);

		// set the file types
		hr = pfd->SetFileTypes(ARRAYSIZE(file_types), file_types);

		// the first element from the array
		hr = pfd->SetFileTypeIndex(1);
		pfd->SetTitle(L"Browse");

		// Show the dialog
		hr = pfd->Show(hWnd);

		if (SUCCEEDED(hr))
		{
			IShellItem* psiResult;
			hr = pfd->GetResult(&psiResult);
			if (SUCCEEDED(hr)) {
				hr = psiResult->GetDisplayName(SIGDN_FILESYSPATH, &path);
			}
			pfd->Release();
		}
	}
	else
	{
		wchar_t szFile[MAX_PATH];
		OPENFILENAME ofn = { sizeof(ofn) };
		ofn.hwndOwner = m_hWnd;
		ofn.lpstrFile = szFile;
		ofn.lpstrFile[0] = '\0';
		ofn.nMaxFile = sizeof(szFile);
		ofn.lpstrFilter = L"All Picture Files (*.bmp;*.gif;*.jpg;*.jpeg;*.dib;*.png)\0*.bmp;*.gif;*.jpg;*.jpeg;*.dib;*.png\0";
		ofn.nFilterIndex = 1;
		ofn.lpstrFileTitle = NULL;
		ofn.nMaxFileTitle = 0;
		ofn.lpstrInitialDir = NULL;
		ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

		if (GetOpenFileName(&ofn) == TRUE)
		{
			path = ofn.lpstrFile;
		}
	}
	if (path && lstrlen(path) != 0)
	{
		int inde = AddItem(hListView, ListView_GetItemCount(hListView), path);
		ListView_SetItemState(hListView, -1, 0, LVIS_SELECTED);
		ListView_SetItemState(hListView, inde, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
		ListView_EnsureVisible(hListView, inde, FALSE);
	}
	return 0;
}

BOOL CBackgroundDlgProc::OnColorPick(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	selectedTheme->newColor = m_btnColor.GetColor();
	if (selectedTheme->selectedScheme)
		selectedTheme->selectedScheme->rgb[COLOR_BACKGROUND] = selectedTheme->newColor;
	_UpdateButtonBmp();
	_UpdatePreview(UPDATE_SOLIDCLR);

	SetModified(TRUE);
	return 0;
}

BOOL CBackgroundDlgProc::OnDeskCustomize(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	/*
	WTL::CPropertySheet sheet(L"Display Properties");
	sheet.m_psh.dwFlags |= PSH_NOAPPLYNOW;

	// use the dialog template from shell32
	HINSTANCE hShell32 = LoadLibraryEx(L"shell32.dll", NULL, LOAD_LIBRARY_AS_DATAFILE);
	if (hShell32)
	{
		HINSTANCE hOldRes = _AtlBaseModule.GetResourceInstance();
		_AtlBaseModule.SetResourceInstance(hShell32);

		CDesktopIconsDlg dlg;
		sheet.AddPage(dlg);
		_AtlBaseModule.SetResourceInstance(hOldRes);

		FreeLibrary(hShell32);
	}
	sheet.DoModal();
	*/

	ShellExecute(0, L"open", L"Rundll32.exe", L"shell32.dll,Control_RunDLL desk.cpl,,0", 0, SW_SHOW);
	return 0;
}

BOOL CBackgroundDlgProc::OnWallpaperSelection(WPARAM wParam, LPNMHDR nmhdr, BOOL& bHandled)
{
	if (fProgrammaticSelection) return 0;

	LPNMLISTVIEW pnmv = (LPNMLISTVIEW)nmhdr;
	if (!((pnmv->uNewState ^ pnmv->uOldState) & LVIS_SELECTED))
		return 0;

	int count = ListView_GetSelectedCount(hListView);
	if (count == 0)
		return 0;

	carouselWallpapers.clear();
	int idx = -1;
	while ((idx = ListView_GetNextItem(hListView, idx, LVNI_SELECTED)) != -1)
	{
		if (idx == 0) continue; // "(none)"
		LPWSTR itemPath = GetWallpaperPath(hListView, idx);
		if (itemPath && PathFileExists(itemPath))
			carouselWallpapers.push_back(itemPath);
	}

	selectedTheme->fSlideshowSelection = false;
	selectedTheme->customWallpaperSelection = true;

	if (carouselWallpapers.empty())
	{
		::EnableWindow(hPosCombobox, FALSE);
		selectedTheme->wallpaperPath = L"";
		selectedTheme->wallpaperType = WT_NOWALL;
		selCount = 1;
		fWallpaperApply = FALSE;
	}
	else if (carouselWallpapers.size() == 1)
	{
		::EnableWindow(hPosCombobox, TRUE);
		selectedTheme->wallpaperPath = carouselWallpapers[0];
		selectedTheme->wallpaperType = WT_PICTURE;
		selCount = 1;
		fWallpaperApply = FALSE;
	}
	else
	{
		::EnableWindow(hPosCombobox, TRUE);
		selectedTheme->wallpaperPath = carouselWallpapers[0];
		selectedTheme->wallpaperType = WT_SLIDESHOW;
		selCount = (int)carouselWallpapers.size();
		fWallpaperApply = TRUE;
	}

	_UpdatePreview(UPDATE_WALLPAPER | UPDATE_SOLIDCLR);
	SetModified(TRUE);
	return 0;
}


BOOL CBackgroundDlgProc::OnSettingChange(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
	printf("WM_SETTINGCHANGED:\n");
	if (fWallpaperApply)
	{
		fWallpaperApply = FALSE;
		return 0;
	}
	AddMissingWallpapers();
	SelectCurrentWallpaper();
	return 0;
}

BOOL CBackgroundDlgProc::OnSlideshowBegin(UINT, WPARAM, LPARAM, BOOL&)
{
	fProgrammaticSelection = TRUE;
	carouselWallpapers.clear();
	selCount = 0;
	ListView_SetItemState(hListView, -1, 0, LVIS_SELECTED);
	return 0;
}

BOOL CBackgroundDlgProc::OnAddSlideshowItems(UINT, WPARAM, LPARAM lParam, BOOL&)
{
	fProgrammaticSelection = TRUE;
	wchar_t* path = (wchar_t*)lParam;

	int inde = FindWallpaperIndex(path);
	if (inde == -1)
	{
		inde = AddItem(hListView, ListView_GetItemCount(hListView), path);
	}

	LPWSTR storedPath = GetWallpaperPath(hListView, inde);
	if (storedPath)
	{
		carouselWallpapers.push_back(storedPath);
		selCount++;
	}

	ListView_SetItemState(hListView, inde, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
	ListView_EnsureVisible(hListView, inde, FALSE);

	CoTaskMemFree(path);
	fWallpaperApply = FALSE;
	SetModified(FALSE);

	fProgrammaticSelection = FALSE;
	return 0;
}

BOOL CBackgroundDlgProc::OnSlideshowEnd(UINT, WPARAM, LPARAM, BOOL&)
{
	fProgrammaticSelection = FALSE;
	selectedTheme->fSlideshowSelection = false;
	if (selectedTheme->wallpaperPath.empty() && !carouselWallpapers.empty())
	{
		selectedTheme->wallpaperPath = carouselWallpapers[0];
		_UpdatePreview(UPDATE_WALLPAPER | UPDATE_SOLIDCLR);
	}
	SetModified(FALSE);
	return 0;
}

BOOL CBackgroundDlgProc::OnApply()
{
	bool changed = false;

	if (selectedTheme->posChanged != -1)
	{
		int index = ComboBox_GetCurSel(hPosCombobox);
		pDesktopWallpaper->SetPosition((DESKTOP_WALLPAPER_POSITION)index);
		selectedTheme->posChanged = -1;
		changed = true;
	}
	if (selectedTheme->newColor != 0xB0000000)
	{
		COLORREF clr = selectedTheme->newColor;
		if (selectedTheme->selectedScheme)
			selectedTheme->selectedScheme->rgb[COLOR_BACKGROUND] = clr;

		pDesktopWallpaper->SetBackgroundColor(clr);
		int elem = COLOR_BACKGROUND;
		SetSysColors(1, &elem, &clr);

		selectedTheme->newColor = 0xB0000000;
		changed = true;
	}
	if (selectedTheme->customWallpaperSelection)
	{
		//selectedTheme->fSlideshowSelection = selectedTheme->wallpaperType == WT_SLIDESHOW;
		pDesktopWallpaper->Enable(selectedTheme->wallpaperType != WT_NOWALL);

		if (selectedTheme->wallpaperType == WT_NOWALL)
		{
			pDesktopWallpaper->SetSlideshow(0);
		}
		else if (selectedTheme->wallpaperType == WT_PICTURE)
		{
			pDesktopWallpaper->SetSlideshow(0);

			pDesktopWallpaper->SetWallpaper(NULL, selectedTheme->wallpaperPath.c_str());
			fWallpaperApply = TRUE;
		}
		else if (selectedTheme->wallpaperType == WT_SLIDESHOW)
		{
			fWallpaperApply = TRUE;

			std::vector<PIDLIST_ABSOLUTE> pidlList;

			for (LPWSTR path : carouselWallpapers)
			{
				IShellItem* pShellItem = NULL;
				PIDLIST_ABSOLUTE pidlNew = nullptr;
				SHCreateItemFromParsingName(path, NULL, IID_PPV_ARGS(&pShellItem));
				HRESULT hr = SHGetIDListFromObject(pShellItem, &pidlNew);
				if (SUCCEEDED(hr))
				{
					pidlList.push_back(pidlNew);
				}
			}

			IShellItemArray* ppNewArray;
			SHCreateShellItemArrayFromIDLists(pidlList.size(), const_cast<LPCITEMIDLIST*>(pidlList.data()), &ppNewArray);
			pDesktopWallpaper->SetSlideshow(ppNewArray);

			selectedTheme->wallpaperPath = carouselWallpapers[0];
		}
		selectedTheme->customWallpaperSelection = false;
		changed = true;
	}

	if (changed)
	{
		selectedTheme->updateWallThemesPg = true;
		selectedTheme->useDesktopColor = true;

		// reliably refresh unsaved theme
		WCHAR szCustomThemePath[MAX_PATH];
		ExpandEnvironmentStrings(L"%localappdata%\\Microsoft\\Windows\\Themes\\Custom.theme", szCustomThemePath, MAX_PATH);

		DeleteFile(szCustomThemePath);
	}

	_UpdatePreview(UPDATE_WALLPAPER | UPDATE_SOLIDCLR);
	_UpdateButtonBmp();

	SetModified(FALSE);
	return 0;
}

BOOL CBackgroundDlgProc::OnSetActive()
{
	selectionPicker = false;
	_UpdateButtonBmp();

	if (selectedTheme->newColor != 0xB0000000)
		_UpdatePreview(UPDATE_SOLIDCLR);

	if (!selectedTheme->customWallpaperSelection && !fWallpaperApply)
	{
		AddMissingWallpapers();
		
		if (!fInit) SelectCurrentWallpaper();
		else fInit = FALSE;

		if (selectedTheme->posChanged == -1)
		{
			// update wallpaper position 
			DESKTOP_WALLPAPER_POSITION pos;
			pDesktopWallpaper->GetPosition(&pos);
			ComboBox_SetCurSel(hPosCombobox, pos);
		}
	}
	_TerminateProcess(pi);
	return 0;
}


#pragma region ListView helpers
int CBackgroundDlgProc::AddItem(HWND hListView, int rowIndex, LPCWSTR text)
{
	int img = 0;
	if (text && rowIndex > 0) img = _GetIconIndex(PathFindExtension(text));

	WCHAR displayName[MAX_PATH] = { 0 };
	if (text)
	{
		StringCchCopy(displayName, ARRAYSIZE(displayName), PathFindFileName(text));
		if (rowIndex > 0)
		{
			PathRemoveExtension(displayName);
		}
	}

	// why is winapi so ass
	LVITEM lvItem = { 0 };
	lvItem.mask = LVIF_TEXT | LVIF_PARAM | LVIF_IMAGE;
	lvItem.iItem = rowIndex;
	lvItem.iSubItem = 0;
	lvItem.iImage = img;
	lvItem.pszText = displayName;
	lvItem.lParam = (LPARAM)StrDup(text);

	return ListView_InsertItem(hListView, &lvItem);
}

int CBackgroundDlgProc::AddColumn(HWND hListView, int width)
{
	LVCOLUMN lvc = { 0 };
	lvc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
	lvc.cx = width;
	lvc.pszText = (LPWSTR)L"";
	lvc.iSubItem = 0;
	return ListView_InsertColumn(hListView, 0, &lvc);
}

LPWSTR CBackgroundDlgProc::GetWallpaperPath(HWND hListView, int iIndex)
{
	LVITEM item = { 0 };
	item.iItem = iIndex;
	item.iSubItem = 0;
	item.cchTextMax = 256;
	item.mask = LVIF_PARAM;
	ListView_GetItem(hListView, &item);
	return (LPWSTR)item.lParam;
}

int CBackgroundDlgProc::FindWallpaperIndex(LPCWSTR path)
{
	if (!path || !*path) return -1;

	int count = ListView_GetItemCount(hListView);
	for (int i = 1; i < count; ++i)
	{
		LPWSTR itemPath = GetWallpaperPath(hListView, i);
		if (itemPath && StrCmpI(itemPath, path) == 0)
		{
			return i;
		}
	}
	return -1;
}
#pragma endregion

void CBackgroundDlgProc::AddMissingWallpapers()
{
	int inde = FindWallpaperIndex(selectedTheme->wallpaperPath.c_str());
	if (inde == -1 && !selectedTheme->wallpaperPath.empty())
	{
		if (PathFileExists(selectedTheme->wallpaperPath.c_str()))
		{
			AddItem(hListView, ListView_GetItemCount(hListView), selectedTheme->wallpaperPath.c_str());
		}
	}
}

void CBackgroundDlgProc::SelectCurrentWallpaper()
{
	::EnableWindow(hPosCombobox, selectedTheme->wallpaperType != WT_NOWALL);

	int index = 0;
	if (selectedTheme->wallpaperType != WT_NOWALL)
	{
		index = FindWallpaperIndex(selectedTheme->wallpaperPath.c_str());
	}

	fProgrammaticSelection = TRUE;
	ListView_SetItemState(hListView, -1, 0, LVIS_SELECTED);
	ListView_SetItemState(hListView, index, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
	fProgrammaticSelection = FALSE;
	ListView_EnsureVisible(hListView, index, FALSE);

	_UpdatePreview(UPDATE_WALLPAPER | UPDATE_SOLIDCLR);

	if (selectedTheme->wallpaperType == WT_SLIDESHOW)
	{
		// select slideshow wallpapers on a different thread, since its expensive
		SlideshowThreadData* data = new SlideshowThreadData();
		data->wnd = m_hWnd;
		data->iTheme = currentITheme;
		_beginthread(SlideshowWorkerThread, 0, data);
	}

	SetModified(FALSE);
}

void CBackgroundDlgProc::_UpdateButtonBmp()
{
	m_btnColor.SetColor(GetDeskopColor());
}

void CBackgroundDlgProc::_UpdatePreview(UINT uFlags)
{
	HBITMAP bmp;
	if (!pWndPreview)
	{
		pWndPreview = Make<CWindowPreview>(backPreviewSize, nullptr, 0, PAGETYPE::PT_BACKGROUND, nullptr, GetDpiForWindow(m_hWnd));
		pWndPreview->GetPreviewImage(&bmp);

	}
	else
	{
		pWndPreview->GetUpdatedPreviewImage(nullptr, nullptr, &bmp, uFlags);
	}
	SetBitmap(hBackPreview, bmp);
}

int CBackgroundDlgProc::_GetIconIndex(LPCWSTR ext)
{
	int index = -1;
	for (int i = 0; i < _cIconCache; ++i)
	{
		if (StrCmpI(_iconCache[i].ext, ext) == 0) return _iconCache[i].index;
	}

	SHFILEINFO sh{};
	SHGetFileInfo(ext, FILE_ATTRIBUTE_NORMAL, &sh, sizeof(sh), SHGFI_ICON | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES);
	if (sh.hIcon)
	{
		index = ImageList_AddIcon(hml, sh.hIcon);
		if (sh.hIcon) DestroyIcon(sh.hIcon);

		if (_cIconCache < ARRAYSIZE(_iconCache))
		{
			StringCchCopy(_iconCache[_cIconCache].ext, ARRAYSIZE(_iconCache[_cIconCache].ext), ext);
			_iconCache[_cIconCache++].index = index;
		}
	}
	return index;
}
