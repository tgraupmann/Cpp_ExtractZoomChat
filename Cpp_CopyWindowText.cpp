#include <iostream>
#include <Windows.h>
#include <string>
#include <vector>
#include <ole2.h>
#include <objbase.h> // Include for IID_PPV_ARGS
#include <UIAutomation.h>
#include <sstream> // Required for ostringstream

// Helper function to trim leading and trailing whitespace from a wstring
std::wstring TrimWhitespace(const std::wstring& str) {
    const std::wstring whitespace = L" \t\n\r\f\v";
    size_t first = str.find_first_not_of(whitespace);
    if (std::wstring::npos == first) {
        return L""; // No non-whitespace characters
    }
    size_t last = str.find_last_not_of(whitespace);
    return str.substr(first, (last - first + 1));
}

// Struct to pass data to the EnumChildWindows callback
struct EnumHwndData {
    int indent;
    HANDLE hConsole;
};

// Callback function for EnumChildWindows to log details about child windows
BOOL CALLBACK EnumChildProc(HWND hwnd, LPARAM lParam) {
    EnumHwndData* pData = reinterpret_cast<EnumHwndData*>(lParam);
    int indent = pData->indent + 3; // Indent further for children

    for (int k = 0; k < indent; ++k) std::wcout << L"  ";

    wchar_t className[256];
    GetClassNameW(hwnd, className, 256);

    wchar_t windowText[256];
    GetWindowTextW(hwnd, windowText, 256);

    std::wcout << L"-> Child HWND: 0x" << hwnd
        << L", Class: \"" << className
        << L"\", Text: \"" << windowText << L"\"" << std::endl;

    return TRUE; // Continue enumeration
}


// Forward declarations
void WalkUiaTree(IUIAutomation* pUia, IUIAutomationElement* pElement, int indent, HANDLE hConsole, std::vector<IUIAutomationElement*>& visited);
void PrintElementDetails(IUIAutomation* pUia, IUIAutomationElement* pElement, int indent, HANDLE hConsole);

// Main UIA processing function for a window.
void ProcessWindowWithUIA(IUIAutomation* pUia, HWND hwnd, HANDLE hConsole) {
    if (!pUia || !IsWindow(hwnd)) {
        return;
    }

    IUIAutomationElement* pRootElement = NULL;
    HRESULT hr = pUia->ElementFromHandle(hwnd, &pRootElement);

    if (SUCCEEDED(hr) && pRootElement != NULL) {
        BSTR bstrName = NULL;
        if (SUCCEEDED(pRootElement->get_CurrentName(&bstrName)) && bstrName) {
            std::wstring trimmedName = TrimWhitespace(bstrName);
            if (!trimmedName.empty()) {
                std::wcout << L"\nActive Window Title: " << trimmedName << std::endl;
            }
            SysFreeString(bstrName);
        }

        std::vector<IUIAutomationElement*> visited;
        WalkUiaTree(pUia, pRootElement, 0, hConsole, visited);

        for (IUIAutomationElement* el : visited) {
            el->Release();
        }
        visited.clear();
        pRootElement->Release();
    }
    else {
        std::wcout << L"\nActive window has no title or could not be accessed via UIA." << std::endl;
    }
}

// Helper function to print all details for a single UI Automation element.
void PrintElementDetails(IUIAutomation* pUia, IUIAutomationElement* pElement, int indent, HANDLE hConsole) {
    if (!pUia || !pElement) {
        return;
    }

    auto print_detail = [&](const std::wstring& label, BSTR value) {
        if (value && SysStringLen(value) > 0) {
            std::wstring trimmedValue = TrimWhitespace(value);
            if (!trimmedValue.empty()) {
                for (int i = 0; i < indent + 1; ++i) std::wcout << L"  ";
                std::wcout << L"... " << label << L": " << trimmedValue << std::endl;
            }
        }
        };

    BSTR bstrName = NULL;
    CONTROLTYPEID controlType;
    pElement->get_CurrentName(&bstrName);
    pElement->get_CurrentControlType(&controlType);

    for (int i = 0; i < indent; ++i) std::wcout << L"  ";
    std::wstring nameStr = L"(No Name)";
    if (bstrName && SysStringLen(bstrName) > 0) {
        std::wstring trimmedName = TrimWhitespace(bstrName);
        if (!trimmedName.empty()) nameStr = trimmedName;
        else nameStr = L"(Whitespace Only)";
    }
    std::wcout << L"-> ControlType: " << controlType << L", Name: " << nameStr << std::endl;

    BSTR bstrLocalizedControlType = NULL;
    if (SUCCEEDED(pElement->get_CurrentLocalizedControlType(&bstrLocalizedControlType)) && bstrLocalizedControlType) {
        std::wstring trimmedLCT = TrimWhitespace(bstrLocalizedControlType);
        if (!trimmedLCT.empty()) {
            for (int i = 0; i < indent + 1; ++i) std::wcout << L"  ";
            SetConsoleTextAttribute(hConsole, FOREGROUND_GREEN | FOREGROUND_INTENSITY);
            std::wcout << L"... LocalizedControlType: " << trimmedLCT << std::endl;
            SetConsoleTextAttribute(hConsole, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
        }
        SysFreeString(bstrLocalizedControlType);
    }

    // --- Exhaustive Pattern Enumeration ---
    std::wstring supportedPatterns;
    auto check_pattern = [&](PATTERNID patternId, const std::wstring& patternName, std::wstring& patternList) {
        IUnknown* pPattern = NULL;
        if (SUCCEEDED(pElement->GetCurrentPattern(patternId, &pPattern)) && pPattern) {
            if (!patternList.empty()) patternList += L", ";
            patternList += patternName;
            pPattern->Release();
        }
        };

    check_pattern(UIA_ValuePatternId, L"Value", supportedPatterns);
    check_pattern(UIA_TextPatternId, L"Text", supportedPatterns);
    check_pattern(UIA_SelectionPatternId, L"Selection", supportedPatterns);
    check_pattern(UIA_GridPatternId, L"Grid", supportedPatterns);
    check_pattern(UIA_TablePatternId, L"Table", supportedPatterns);
    check_pattern(UIA_ItemContainerPatternId, L"ItemContainer", supportedPatterns);
    check_pattern(UIA_VirtualizedItemPatternId, L"VirtualizedItem", supportedPatterns);
    check_pattern(UIA_ScrollPatternId, L"Scroll", supportedPatterns);
    check_pattern(UIA_InvokePatternId, L"Invoke", supportedPatterns);
    check_pattern(UIA_TogglePatternId, L"Toggle", supportedPatterns);
    check_pattern(UIA_ExpandCollapsePatternId, L"ExpandCollapse", supportedPatterns);

    for (int i = 0; i < indent + 1; ++i) std::wcout << L"  ";
    std::wcout << L"... Supported Patterns: [" << (supportedPatterns.empty() ? L"None" : supportedPatterns) << L"]" << std::endl;

    // --- Detailed logic for List-like controls ---
    if (controlType == UIA_ListControlTypeId) {
        for (int i = 0; i < indent + 1; ++i) std::wcout << L"  ";
        SetConsoleTextAttribute(hConsole, FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
        std::wcout << L"... Deep Item Analysis (List Control):" << std::endl;
        SetConsoleTextAttribute(hConsole, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);

        // Create conditions for various potential item types
        IUIAutomationCondition* pCondListItem = NULL, * pCondText = NULL, * pCondCustom = NULL, * pCondPane = NULL;
        VARIANT var;
        var.vt = VT_I4;

        var.lVal = UIA_ListItemControlTypeId;
        pUia->CreatePropertyCondition(UIA_ControlTypePropertyId, var, &pCondListItem);
        var.lVal = UIA_TextControlTypeId;
        pUia->CreatePropertyCondition(UIA_ControlTypePropertyId, var, &pCondText);
        var.lVal = UIA_CustomControlTypeId;
        pUia->CreatePropertyCondition(UIA_ControlTypePropertyId, var, &pCondCustom);
        var.lVal = UIA_PaneControlTypeId;
        pUia->CreatePropertyCondition(UIA_ControlTypePropertyId, var, &pCondPane);

        // Combine them into a single OR condition
        IUIAutomationCondition* pCombinedOr = NULL, * pTempOr = NULL, * pFinalOr = NULL;
        if (pCondListItem && pCondText) pUia->CreateOrCondition(pCondListItem, pCondText, &pTempOr);
        if (pTempOr && pCondCustom) pUia->CreateOrCondition(pTempOr, pCondCustom, &pCombinedOr);
        if (pCombinedOr && pCondPane) pUia->CreateOrCondition(pCombinedOr, pCondPane, &pFinalOr);

        if (pFinalOr) {
            IUIAutomationElementArray* pItems = NULL;
            pElement->FindAll(TreeScope_Descendants, pFinalOr, &pItems);
            if (pItems) {
                int itemCount = 0;
                pItems->get_Length(&itemCount);
                for (int i = 0; i < indent + 2; ++i) std::wcout << L"  ";
                std::wcout << L"- Potential Items Found (Descendants): " << itemCount << std::endl;

                if (itemCount > 0) {
                    for (int i = 0; i < indent + 2; ++i) std::wcout << L"  ";
                    std::wcout << L"- Item Names:" << std::endl;
                    for (int j = 0; j < itemCount; ++j) {
                        IUIAutomationElement* pItem = NULL;
                        if (SUCCEEDED(pItems->GetElement(j, &pItem)) && pItem) {
                            BSTR bstrItemName = NULL;
                            if (SUCCEEDED(pItem->get_CurrentName(&bstrItemName)) && bstrItemName && SysStringLen(bstrItemName) > 0) {
                                for (int k = 0; k < indent + 3; ++k) std::wcout << L"  ";
                                std::wcout << L"- \"" << bstrItemName << L"\"" << std::endl;
                                SysFreeString(bstrItemName);
                            }
                            pItem->Release();
                        }
                    }
                }
                pItems->Release();
            }
        }
        // Cleanup conditions
        if (pCondListItem) pCondListItem->Release();
        if (pCondText) pCondText->Release();
        if (pCondCustom) pCondCustom->Release();
        if (pCondPane) pCondPane->Release();
        if (pTempOr) pTempOr->Release();
        if (pCombinedOr) pCombinedOr->Release();
        if (pFinalOr) pFinalOr->Release();
    }

    // --- Exhaustive Property Dump for ALL elements ---
    for (int i = 0; i < indent + 1; ++i) std::wcout << L"  ";
    std::wcout << L"... Verbose Property Dump:" << std::endl;

    VARIANT varNativeHandle;
    VariantInit(&varNativeHandle);

    auto print_variant_property = [&](const std::wstring& label, PROPERTYID propId) {
        VARIANT varValue;
        VariantInit(&varValue);
        if (SUCCEEDED(pElement->GetCurrentPropertyValue(propId, &varValue))) {
            if (propId == UIA_NativeWindowHandlePropertyId) VariantCopy(&varNativeHandle, &varValue);

            if (varValue.vt != VT_EMPTY && varValue.vt != VT_NULL) {
                for (int i = 0; i < indent + 2; ++i) std::wcout << L"  ";
                std::wcout << L"- " << label << L": ";

                if (varValue.vt == VT_BOOL) std::wcout << (varValue.boolVal == VARIANT_TRUE ? L"True" : L"False");
                else if (varValue.vt == VT_BSTR) std::wcout << (SysStringLen(varValue.bstrVal) > 0 ? varValue.bstrVal : L"\"\"");
                else if (varValue.vt == VT_I4) std::wcout << varValue.lVal;
                else if (varValue.vt == VT_R8) std::wcout << varValue.dblVal;
                else if (propId == UIA_RuntimeIdPropertyId && varValue.vt == (VT_I4 | VT_ARRAY)) {
                    SAFEARRAY* pSafeArray = varValue.parray;
                    if (pSafeArray) {
                        long lowerBound, upperBound;
                        SafeArrayGetLBound(pSafeArray, 1, &lowerBound);
                        SafeArrayGetUBound(pSafeArray, 1, &upperBound);
                        std::wostringstream oss;
                        oss << L"[";
                        for (long i = lowerBound; i <= upperBound; i++) {
                            int val;
                            SafeArrayGetElement(pSafeArray, &i, &val);
                            oss << val << (i == upperBound ? L"" : L", ");
                        }
                        oss << L"]";
                        std::wcout << oss.str();
                    }
                }
                else if (varValue.vt == (VT_R8 | VT_ARRAY)) { // BoundingRectangle
                    SAFEARRAY* sa = varValue.parray;
                    if (sa && SafeArrayGetDim(sa) == 1) {
                        double rect[4];
                        for (long i = 0; i < 4; ++i) SafeArrayGetElement(sa, &i, &rect[i]);
                        std::wcout << L"[L: " << rect[0] << L", T: " << rect[1] << L", W: " << rect[2] << L", H: " << rect[3] << L"]";
                    }
                }
                else std::wcout << L"(VT: " << varValue.vt << L")";
                std::wcout << std::endl;
            }
            VariantClear(&varValue);
        }
        };

    print_variant_property(L"AcceleratorKey", UIA_AcceleratorKeyPropertyId);
    print_variant_property(L"AccessKey", UIA_AccessKeyPropertyId);
    print_variant_property(L"AriaProperties", UIA_AriaPropertiesPropertyId);
    print_variant_property(L"AriaRole", UIA_AriaRolePropertyId);
    print_variant_property(L"AutomationId", UIA_AutomationIdPropertyId);
    print_variant_property(L"BoundingRectangle", UIA_BoundingRectanglePropertyId);
    print_variant_property(L"ClassName", UIA_ClassNamePropertyId);
    print_variant_property(L"ControlType", UIA_ControlTypePropertyId);
    print_variant_property(L"Culture", UIA_CulturePropertyId);
    print_variant_property(L"FrameworkId", UIA_FrameworkIdPropertyId);
    print_variant_property(L"HasKeyboardFocus", UIA_HasKeyboardFocusPropertyId);
    print_variant_property(L"HelpText", UIA_HelpTextPropertyId);
    print_variant_property(L"IsContentElement", UIA_IsContentElementPropertyId);
    print_variant_property(L"IsControlElement", UIA_IsControlElementPropertyId);
    print_variant_property(L"IsEnabled", UIA_IsEnabledPropertyId);
    print_variant_property(L"IsKeyboardFocusable", UIA_IsKeyboardFocusablePropertyId);
    print_variant_property(L"IsOffscreen", UIA_IsOffscreenPropertyId);
    print_variant_property(L"IsPassword", UIA_IsPasswordPropertyId);
    print_variant_property(L"IsRequiredForForm", UIA_IsRequiredForFormPropertyId);
    print_variant_property(L"ItemStatus", UIA_ItemStatusPropertyId);
    print_variant_property(L"ItemType", UIA_ItemTypePropertyId);
    print_variant_property(L"LabeledBy", UIA_LabeledByPropertyId);
    print_variant_property(L"LocalizedControlType", UIA_LocalizedControlTypePropertyId);
    print_variant_property(L"Name", UIA_NamePropertyId);
    print_variant_property(L"NativeWindowHandle", UIA_NativeWindowHandlePropertyId);
    print_variant_property(L"Orientation", UIA_OrientationPropertyId);
    print_variant_property(L"ProcessId", UIA_ProcessIdPropertyId);
    print_variant_property(L"ProviderDescription", UIA_ProviderDescriptionPropertyId);
    print_variant_property(L"RuntimeId", UIA_RuntimeIdPropertyId);


    if (varNativeHandle.vt == VT_I4 && varNativeHandle.lVal != 0) {
        HWND hwndControl = (HWND)varNativeHandle.lVal;
        for (int i = 0; i < indent + 1; ++i) std::wcout << L"  ";
        SetConsoleTextAttribute(hConsole, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY);
        std::wcout << L"... Windows API Interaction (Verbose Log):" << std::endl;

        auto print_api_value = [&](const std::wstring& label, LRESULT value, bool isHex = false) {
            for (int i = 0; i < indent + 2; ++i) std::wcout << L"  ";
            if (isHex) {
                std::wostringstream oss;
                oss << L"0x" << std::hex << value;
                std::wcout << L"- " << label << L": " << oss.str() << std::endl;
            }
            else std::wcout << L"- " << label << L": " << value << std::endl;
            };

        wchar_t cName[256] = { 0 }, wText[256] = { 0 };
        GetClassNameW(hwndControl, cName, 256);
        GetWindowTextW(hwndControl, wText, 256);
        for (int i = 0; i < indent + 2; ++i) std::wcout << L"  ";
        std::wcout << L"- Window Class: " << cName << std::endl;
        for (int i = 0; i < indent + 2; ++i) std::wcout << L"  ";
        std::wcout << L"- Window Text: \"" << wText << L"\"" << std::endl;
        print_api_value(L"Parent HWND", (LRESULT)GetParent(hwndControl), true);
        print_api_value(L"Window Styles", GetWindowLongPtr(hwndControl, GWL_STYLE), true);
        print_api_value(L"Extended Styles", GetWindowLongPtr(hwndControl, GWL_EXSTYLE), true);

        LRESULT itemCount = SendMessage(hwndControl, LB_GETCOUNT, 0, 0);
        if (itemCount != LB_ERR) {
            print_api_value(L"Item Count (LB_GETCOUNT)", itemCount);
        }
        else {
            for (int i = 0; i < indent + 2; ++i) std::wcout << L"  ";
            std::wcout << L"- Not a standard Win32 ListBox." << std::endl;
        }

        for (int i = 0; i < indent + 2; ++i) std::wcout << L"  ";
        std::wcout << L"- Child Windows:" << std::endl;
        EnumHwndData callbackData = { indent, hConsole };
        EnumChildWindows(hwndControl, EnumChildProc, (LPARAM)&callbackData);
        SetConsoleTextAttribute(hConsole, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    }
    VariantClear(&varNativeHandle);

    if (bstrName) SysFreeString(bstrName);
}

void WalkUiaTree(IUIAutomation* pUia, IUIAutomationElement* pElement, int indent, HANDLE hConsole, std::vector<IUIAutomationElement*>& visited) {
    if (!pUia || !pElement) return;

    for (IUIAutomationElement* visitedElement : visited) {
        BOOL areSame = FALSE;
        if (SUCCEEDED(pUia->CompareElements(pElement, visitedElement, &areSame)) && areSame) return;
    }

    pElement->AddRef();
    visited.push_back(pElement);
    PrintElementDetails(pUia, pElement, indent, hConsole);

    IUIAutomationCondition* pTrueCondition = NULL;
    if (SUCCEEDED(pUia->CreateTrueCondition(&pTrueCondition)) && pTrueCondition) {
        IUIAutomationElementArray* pChildren = NULL;
        if (SUCCEEDED(pElement->FindAll(TreeScope_Children, pTrueCondition, &pChildren)) && pChildren) {
            int length = 0;
            pChildren->get_Length(&length);
            for (int i = 0; i < length; i++) {
                IUIAutomationElement* pChild = NULL;
                if (SUCCEEDED(pChildren->GetElement(i, &pChild)) && pChild) {
                    WalkUiaTree(pUia, pChild, indent + 1, hConsole, visited);
                    pChild->Release();
                }
            }
            pChildren->Release();
        }
        pTrueCondition->Release();
    }
}

int main() {
    if (FAILED(CoInitialize(NULL))) {
        std::cerr << "Error: Could not initialize COM library." << std::endl;
        return 1;
    }

    IUIAutomation* pUia = NULL;
    HRESULT hr = CoCreateInstance(CLSID_CUIAutomation, NULL, CLSCTX_INPROC_SERVER, IID_IUIAutomation, (void**)&pUia);
    if (FAILED(hr) || !pUia) {
        std::cerr << "Error: Could not create UI Automation instance." << std::endl;
        CoUninitialize();
        return 1;
    }

    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hConsole == INVALID_HANDLE_VALUE) {
        pUia->Release();
        CoUninitialize();
        return 1;
    }

    std::cout << "Inspecting UI elements. Press ESC to exit.\n";
    HWND lastHwnd = NULL;
    ULONGLONG lastCursorCheckTime = 0;

    while (!(GetAsyncKeyState(VK_ESCAPE) & 0x8000)) {
        HWND currentHwnd = GetForegroundWindow();
        if (currentHwnd != NULL && currentHwnd != lastHwnd) {
            ProcessWindowWithUIA(pUia, currentHwnd, hConsole);
            lastHwnd = currentHwnd;
        }

        ULONGLONG currentTime = GetTickCount64();
        if (currentTime - lastCursorCheckTime > 2000) {
            lastCursorCheckTime = currentTime;
            POINT cursorPoint;
            if (GetCursorPos(&cursorPoint)) {
                IUIAutomationElement* pElementUnderCursor = NULL;
                if (SUCCEEDED(pUia->ElementFromPoint(cursorPoint, &pElementUnderCursor)) && pElementUnderCursor) {
                    SetConsoleTextAttribute(hConsole, FOREGROUND_BLUE | FOREGROUND_INTENSITY | FOREGROUND_GREEN);
                    std::wcout << L"\n--- Element Under Cursor ---" << std::endl;
                    SetConsoleTextAttribute(hConsole, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);

                    std::vector<IUIAutomationElement*> visited;
                    WalkUiaTree(pUia, pElementUnderCursor, 0, hConsole, visited);
                    for (IUIAutomationElement* el : visited) el->Release();
                    pElementUnderCursor->Release();
                }
            }
        }

        Sleep(250);
    }

    std::cout << "\nExiting program." << std::endl;
    pUia->Release();
    CoUninitialize();
    return 0;
}

