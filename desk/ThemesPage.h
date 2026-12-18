#pragma once
#include "pch.h"
#include "wndprvw.h"

#define THEME_ITEM_ONLINE -2
#define THEME_ITEM_BROWSE -3

class CThemeDlgProc
    : public WTL::CPropertyPageImpl<CThemeDlgProc>
{
public:
    enum { IDD = IDD_THEMEDLG };

private:
    static constexpr UINT WM_THEME_REFRESH_DONE = 0x0402;

    BEGIN_MSG_MAP(CThemeDlgProc)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
        COMMAND_HANDLER(1101, CBN_SELCHANGE, OnThemeComboboxChange)
        COMMAND_HANDLER(1107, BN_CLICKED, OnSave)
        COMMAND_HANDLER(1108, BN_CLICKED, OnDelete)

        MESSAGE_HANDLER(WM_THEME_REFRESH_DONE, OnThemeRefreshComplete)
        CHAIN_MSG_MAP(WTL::CPropertyPageImpl<CThemeDlgProc>)
    END_MSG_MAP()

    BOOL OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
    BOOL OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
    BOOL OnThemeComboboxChange(UINT code, UINT id, HWND hWnd, BOOL& bHandled);
    BOOL OnThemeRefreshComplete(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
    BOOL OnDelete(UINT code, UINT id, HWND hWnd, BOOL& bHandled);
    BOOL OnSave(UINT code, UINT id, HWND hWnd, BOOL& bHandled);
    BOOL OnApply();
    BOOL OnSetActive();

    // custom methods
    void ReloadThemeList(LPWSTR customTheme = NULL);
    void UpdateThemeInfo(LPWSTR ws);
    void OpenMoreThemesOnline();
    void OpenBrowse();
    bool IsCustomTheme(LPWSTR pszPath);

    /// variables
    HWND hCombobox;
    HWND hPreview;
    SIZE size;
    int m_nPrevThemeSel;
    bool m_bThemeChanged = false;
    Microsoft::WRL::ComPtr<IWindowPreview> pWndPreview;

    MYWINDOWINFO wnd[1] =
    {
        {
            WT_ACTIVE,
            {33, 33, 250, 33 + 124}
        }
    };

};