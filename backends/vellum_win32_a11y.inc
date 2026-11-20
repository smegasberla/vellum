/*
 * Windows UI Automation server-side provider for Vellum's semantic snapshot.
 * Included by vellum_win32.c; all UIA dependencies are Windows system libraries.
 */
#ifndef VL_WIN32_A11Y_INC
#define VL_WIN32_A11Y_INC

#include <stddef.h>
#include <oleauto.h>

typedef struct w32_a11y_node {
    IRawElementProviderSimple       simple;
    IRawElementProviderFragment     fragment;
    IRawElementProviderFragmentRoot root;
    IInvokeProvider                 invoke;
    IValueProvider                  value;
    IToggleProvider                 toggle;
    IRangeValueProvider             range;
    IExpandCollapseProvider         expand;
    volatile LONG                   refs;
    w32_window                     *window;
    uint32_t                        node_index;
    ui_id                           id;
    uint64_t                        generation;
    bool                            is_root;
} w32_a11y_node;

typedef struct w32_a11y_snapshot {
    ui_id              id;
    uint32_t           node_index;
    uint32_t           parent_node_index;
    ui_accessible_role role;
    uint32_t           state;
    uint64_t           name_hash, help_hash, value_hash;
    BSTR               name, help, value;
    float              value_min, value_max, value_now;
} w32_a11y_snapshot;

#define W32_A11Y_FROM_IFACE(type_, field_, ptr_) \
    ((w32_a11y_node *)((char *)(ptr_) - offsetof(w32_a11y_node, field_)))

static HRESULT STDMETHODCALLTYPE w32_a11y_simple_qi(IRawElementProviderSimple *, REFIID, void **);
static ULONG STDMETHODCALLTYPE w32_a11y_simple_addref(IRawElementProviderSimple *);
static ULONG STDMETHODCALLTYPE w32_a11y_simple_release(IRawElementProviderSimple *);
static HRESULT STDMETHODCALLTYPE w32_a11y_fragment_qi(IRawElementProviderFragment *, REFIID, void **);
static ULONG STDMETHODCALLTYPE w32_a11y_fragment_addref(IRawElementProviderFragment *);
static ULONG STDMETHODCALLTYPE w32_a11y_fragment_release(IRawElementProviderFragment *);
static HRESULT STDMETHODCALLTYPE w32_a11y_root_qi(IRawElementProviderFragmentRoot *, REFIID, void **);
static ULONG STDMETHODCALLTYPE w32_a11y_root_addref(IRawElementProviderFragmentRoot *);
static ULONG STDMETHODCALLTYPE w32_a11y_root_release(IRawElementProviderFragmentRoot *);
static HRESULT STDMETHODCALLTYPE w32_a11y_invoke_qi(IInvokeProvider *, REFIID, void **);
static ULONG STDMETHODCALLTYPE w32_a11y_invoke_addref(IInvokeProvider *);
static ULONG STDMETHODCALLTYPE w32_a11y_invoke_release(IInvokeProvider *);
static HRESULT STDMETHODCALLTYPE w32_a11y_value_qi(IValueProvider *, REFIID, void **);
static ULONG STDMETHODCALLTYPE w32_a11y_value_addref(IValueProvider *);
static ULONG STDMETHODCALLTYPE w32_a11y_value_release(IValueProvider *);
static HRESULT STDMETHODCALLTYPE w32_a11y_toggle_qi(IToggleProvider *, REFIID, void **);
static ULONG STDMETHODCALLTYPE w32_a11y_toggle_addref(IToggleProvider *);
static ULONG STDMETHODCALLTYPE w32_a11y_toggle_release(IToggleProvider *);
static HRESULT STDMETHODCALLTYPE w32_a11y_range_qi(IRangeValueProvider *, REFIID, void **);
static ULONG STDMETHODCALLTYPE w32_a11y_range_addref(IRangeValueProvider *);
static ULONG STDMETHODCALLTYPE w32_a11y_range_release(IRangeValueProvider *);
static HRESULT STDMETHODCALLTYPE w32_a11y_expand_qi(IExpandCollapseProvider *, REFIID, void **);
static ULONG STDMETHODCALLTYPE w32_a11y_expand_addref(IExpandCollapseProvider *);
static ULONG STDMETHODCALLTYPE w32_a11y_expand_release(IExpandCollapseProvider *);

static IRawElementProviderSimpleVtbl w32_a11y_simple_vtbl_full;
static IRawElementProviderFragmentVtbl w32_a11y_fragment_vtbl_full;
static IRawElementProviderFragmentRootVtbl w32_a11y_root_vtbl_full;
static IInvokeProviderVtbl w32_a11y_invoke_vtbl_full;
static IValueProviderVtbl w32_a11y_value_vtbl_full;
static IToggleProviderVtbl w32_a11y_toggle_vtbl_full;
static IRangeValueProviderVtbl w32_a11y_range_vtbl_full;
static IExpandCollapseProviderVtbl w32_a11y_expand_vtbl_full;

static bool w32_a11y_node_at_raw(ui_ctx *ctx, uint32_t raw, ui_accessible_node *out) {
    if (!ctx || !out) return false;
    uint32_t n = ui_accessibility_node_count(ctx);
    for (uint32_t i = 0; i < n; i++) {
        ui_accessible_node node;
        if (ui_accessibility_node_at(ctx, i, &node) && node.node_index == raw) {
            *out = node;
            return true;
        }
    }
    return false;
}

static bool w32_a11y_current(w32_a11y_node *element, ui_accessible_node *out) {
    if (!element || !element->window || !element->window->used ||
        element->generation != element->window->a11y_generation ||
        !element->window->ctx || !out) return false;
    if (element->is_root) {
        memset(out, 0, sizeof(*out));
        out->node_index = UINT32_MAX;
        out->parent_node_index = UINT32_MAX;
        out->role = UI_A11Y_ROLE_GROUP;
        out->rect = (ui_rect){ 0.0f, 0.0f,
            (float)element->window->phys_w / (element->window->dpi_scale > 0.25f ? element->window->dpi_scale : 1.0f),
            (float)element->window->phys_h / (element->window->dpi_scale > 0.25f ? element->window->dpi_scale : 1.0f) };
        out->name = element->window->desc.title;
        element->node_index = UINT32_MAX;
        return true;
    }
    if (element->id) {
        if (!ui_accessibility_find(element->window->ctx, element->id, out)) return false;
        element->node_index = out->node_index;
        return true;
    }
    if (!w32_a11y_node_at_raw(element->window->ctx, element->node_index, out)) return false;
    element->node_index = out->node_index;
    return true;
}

static void w32_a11y_focus_host_window(w32_a11y_node *element) {
    if (!element || !element->window || !element->window->hwnd ||
        element->generation != element->window->a11y_generation) return;
    HWND hwnd = element->window->hwnd;
    if (GetForegroundWindow() != hwnd) (void)SetForegroundWindow(hwnd);
    (void)SetFocus(hwnd);
}

static ULONG w32_a11y_addref_obj(w32_a11y_node *element) {
    return element ? (ULONG)InterlockedIncrement(&element->refs) : 0;
}
static ULONG w32_a11y_release_obj(w32_a11y_node *element) {
    if (!element) return 0;
    LONG refs = InterlockedDecrement(&element->refs);
    if (refs == 0) free(element);
    return refs > 0 ? (ULONG)refs : 0;
}

static bool w32_a11y_supports_invoke(ui_accessible_role role) {
    return role == UI_A11Y_ROLE_BUTTON || role == UI_A11Y_ROLE_LINK ||
           role == UI_A11Y_ROLE_OPTION || role == UI_A11Y_ROLE_MENU_ITEM ||
           role == UI_A11Y_ROLE_TAB || role == UI_A11Y_ROLE_COLUMN_HEADER ||
           role == UI_A11Y_ROLE_CHECKBOX || role == UI_A11Y_ROLE_SWITCH ||
           role == UI_A11Y_ROLE_RADIO || role == UI_A11Y_ROLE_COMBOBOX ||
           role == UI_A11Y_ROLE_TREE_ITEM || role == UI_A11Y_ROLE_COLOR_WELL;
}
static bool w32_a11y_supports_value(ui_accessible_role role) {
    return role == UI_A11Y_ROLE_TEXTBOX || role == UI_A11Y_ROLE_SEARCHBOX ||
           role == UI_A11Y_ROLE_DATE_EDITOR || role == UI_A11Y_ROLE_TIME_EDITOR;
}
static bool w32_a11y_supports_toggle(ui_accessible_role role) {
    return role == UI_A11Y_ROLE_CHECKBOX || role == UI_A11Y_ROLE_SWITCH ||
           role == UI_A11Y_ROLE_RADIO;
}
static bool w32_a11y_supports_range(ui_accessible_role role) {
    return role == UI_A11Y_ROLE_SLIDER || role == UI_A11Y_ROLE_SPIN_BUTTON ||
           role == UI_A11Y_ROLE_PROGRESS;
}
static bool w32_a11y_supports_expand(ui_accessible_role role) {
    return role == UI_A11Y_ROLE_COMBOBOX || role == UI_A11Y_ROLE_BUTTON ||
           role == UI_A11Y_ROLE_TREE_ITEM;
}

static w32_a11y_node *w32_a11y_create(w32_window *window, uint32_t raw_index, bool is_root) {
    if (!window || !window->used) return NULL;
    w32_a11y_node *element = (w32_a11y_node *)calloc(1, sizeof(*element));
    if (!element) return NULL;
    element->simple.lpVtbl = &w32_a11y_simple_vtbl_full;
    element->fragment.lpVtbl = &w32_a11y_fragment_vtbl_full;
    element->root.lpVtbl = &w32_a11y_root_vtbl_full;
    element->invoke.lpVtbl = &w32_a11y_invoke_vtbl_full;
    element->value.lpVtbl = &w32_a11y_value_vtbl_full;
    element->toggle.lpVtbl = &w32_a11y_toggle_vtbl_full;
    element->range.lpVtbl = &w32_a11y_range_vtbl_full;
    element->expand.lpVtbl = &w32_a11y_expand_vtbl_full;
    element->refs = 1;
    element->window = window;
    element->node_index = raw_index;
    element->generation = window->a11y_generation;
    element->is_root = is_root;
    ui_accessible_node node;
    if (w32_a11y_node_at_raw(window->ctx, raw_index, &node)) element->id = node.id;
    return element;
}

static w32_a11y_node *w32_a11y_get_root(w32_window *window) {
    if (!window || !window->used || !window->ctx) return NULL;
    if (window->a11y_root) {
        w32_a11y_node *root = (w32_a11y_node *)window->a11y_root;
        if (root->generation == window->a11y_generation) return root;
        window->a11y_root = NULL;
        (void)w32_a11y_release_obj(root);
    }
    w32_a11y_node *root = w32_a11y_create(window, UINT32_MAX, true);
    window->a11y_root = root;
    return root;
}

static void w32_a11y_destroy_root(w32_window *window) {
    if (!window || !window->a11y_root) return;
    w32_a11y_node *root = (w32_a11y_node *)window->a11y_root;
    window->a11y_root = NULL;
    (void)w32_a11y_release_obj(root);
}

static int w32_a11y_control_type(ui_accessible_role role) {
    switch (role) {
        case UI_A11Y_ROLE_GROUP: return UIA_GroupControlTypeId;
        case UI_A11Y_ROLE_TEXT: case UI_A11Y_ROLE_HEADING: return UIA_TextControlTypeId;
        case UI_A11Y_ROLE_BUTTON: case UI_A11Y_ROLE_COLOR_WELL: return UIA_ButtonControlTypeId;
        case UI_A11Y_ROLE_LINK: return UIA_HyperlinkControlTypeId;
        case UI_A11Y_ROLE_CHECKBOX: return UIA_CheckBoxControlTypeId;
        case UI_A11Y_ROLE_SWITCH: return UIA_ButtonControlTypeId;
        case UI_A11Y_ROLE_RADIO: return UIA_RadioButtonControlTypeId;
        case UI_A11Y_ROLE_SLIDER: return UIA_SliderControlTypeId;
        case UI_A11Y_ROLE_TEXTBOX: case UI_A11Y_ROLE_SEARCHBOX: case UI_A11Y_ROLE_TIME_EDITOR:
            return UIA_EditControlTypeId;
        case UI_A11Y_ROLE_COMBOBOX: return UIA_ComboBoxControlTypeId;
        case UI_A11Y_ROLE_OPTION: case UI_A11Y_ROLE_LIST_ITEM: return UIA_ListItemControlTypeId;
        case UI_A11Y_ROLE_TAB_LIST: return UIA_TabControlTypeId;
        case UI_A11Y_ROLE_TAB: return UIA_TabItemControlTypeId;
        case UI_A11Y_ROLE_MENU_BAR: return UIA_MenuBarControlTypeId;
        case UI_A11Y_ROLE_MENU: return UIA_MenuControlTypeId;
        case UI_A11Y_ROLE_MENU_ITEM: return UIA_MenuItemControlTypeId;
        case UI_A11Y_ROLE_SEPARATOR: return UIA_SeparatorControlTypeId;
        case UI_A11Y_ROLE_DIALOG: return UIA_WindowControlTypeId;
        case UI_A11Y_ROLE_LIST: return UIA_ListControlTypeId;
        case UI_A11Y_ROLE_TABLE: return UIA_TableControlTypeId;
        case UI_A11Y_ROLE_ROW: case UI_A11Y_ROLE_CELL: return UIA_DataItemControlTypeId;
        case UI_A11Y_ROLE_COLUMN_HEADER: return UIA_HeaderItemControlTypeId;
        case UI_A11Y_ROLE_IMAGE: return UIA_ImageControlTypeId;
        case UI_A11Y_ROLE_STATUS: return UIA_StatusBarControlTypeId;
        case UI_A11Y_ROLE_PROGRESS: return UIA_ProgressBarControlTypeId;
        case UI_A11Y_ROLE_TREE: return UIA_TreeControlTypeId;
        case UI_A11Y_ROLE_TREE_ITEM: return UIA_TreeItemControlTypeId;
        case UI_A11Y_ROLE_SPIN_BUTTON: return UIA_SpinnerControlTypeId;
        case UI_A11Y_ROLE_DATE_EDITOR: return UIA_EditControlTypeId;
        default: return UIA_CustomControlTypeId;
    }
}

static BSTR w32_a11y_utf8_bstr(const char *text) {
    if (!text) return SysAllocString(L"");
    int chars = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    if (chars <= 0) return SysAllocString(L"");
    wchar_t *wide = (wchar_t *)malloc((size_t)chars * sizeof(wchar_t));
    if (!wide) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, chars);
    BSTR result = SysAllocString(wide);
    free(wide);
    return result;
}

static void w32_a11y_screen_rect(w32_a11y_node *element, const ui_accessible_node *node,
                                  double *left, double *top, double *width, double *height) {
    POINT origin = { 0, 0 };
    if (element && element->window && element->window->hwnd)
        ClientToScreen(element->window->hwnd, &origin);
    float scale = element && element->window && element->window->dpi_scale > 0.25f
                    ? element->window->dpi_scale : 1.0f;
    *left = (double)origin.x + (double)node->rect.x * scale;
    *top = (double)origin.y + (double)node->rect.y * scale;
    *width = (double)node->rect.w * scale;
    *height = (double)node->rect.h * scale;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_get_options(IRawElementProviderSimple *self,
                                                         enum ProviderOptions *out) {
    if (!out) return E_POINTER;
    *out = ProviderOptions_ServerSideProvider;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, simple, self);
    ui_accessible_node node;
    return w32_a11y_current(element, &node) ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_get_pattern(IRawElementProviderSimple *self,
                                                        PATTERNID pattern, IUnknown **out) {
    if (!out) return E_POINTER;
    *out = NULL;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, simple, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    IUnknown *provider = NULL;
    if (pattern == UIA_InvokePatternId && w32_a11y_supports_invoke(node.role))
        provider = (IUnknown *)&element->invoke;
    else if (pattern == UIA_ValuePatternId && w32_a11y_supports_value(node.role))
        provider = (IUnknown *)&element->value;
    else if (pattern == UIA_TogglePatternId && w32_a11y_supports_toggle(node.role))
        provider = (IUnknown *)&element->toggle;
    else if (pattern == UIA_RangeValuePatternId && w32_a11y_supports_range(node.role))
        provider = (IUnknown *)&element->range;
    else if (pattern == UIA_ExpandCollapsePatternId && w32_a11y_supports_expand(node.role))
        provider = (IUnknown *)&element->expand;
    if (provider) {
        w32_a11y_addref_obj(element);
        *out = provider;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_get_property(IRawElementProviderSimple *self,
                                                         PROPERTYID property, VARIANT *out) {
    if (!out) return E_POINTER;
    VariantInit(out);
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, simple, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    switch (property) {
        case UIA_ControlTypePropertyId:
            out->vt = VT_I4; out->lVal = w32_a11y_control_type(node.role); break;
        case UIA_NamePropertyId:
            out->vt = VT_BSTR; out->bstrVal = w32_a11y_utf8_bstr(node.name); break;
        case UIA_HelpTextPropertyId:
            out->vt = VT_BSTR; out->bstrVal = w32_a11y_utf8_bstr(node.description); break;
        case UIA_AutomationIdPropertyId: {
            wchar_t buf[40];
            if (node.id) _snwprintf(buf, 39, L"%016llX", (unsigned long long)node.id);
            else _snwprintf(buf, 39, L"node-%u", node.node_index);
            buf[39] = 0;
            out->vt = VT_BSTR; out->bstrVal = SysAllocString(buf);
            break;
        }
        case UIA_ClassNamePropertyId:
            out->vt = VT_BSTR; out->bstrVal = SysAllocString(L"VellumElement"); break;
        case UIA_IsEnabledPropertyId:
            out->vt = VT_BOOL; out->boolVal = (node.state & UI_A11Y_STATE_DISABLED) ? VARIANT_FALSE : VARIANT_TRUE; break;
        case UIA_IsKeyboardFocusablePropertyId:
            out->vt = VT_BOOL; out->boolVal = (node.state & UI_A11Y_STATE_FOCUSABLE) ? VARIANT_TRUE : VARIANT_FALSE; break;
        case UIA_HasKeyboardFocusPropertyId:
            out->vt = VT_BOOL; out->boolVal = (node.state & UI_A11Y_STATE_FOCUSED) ? VARIANT_TRUE : VARIANT_FALSE; break;
        case UIA_IsPasswordPropertyId:
            out->vt = VT_BOOL; out->boolVal = (node.state & UI_A11Y_STATE_PROTECTED) ? VARIANT_TRUE : VARIANT_FALSE; break;
        case UIA_ValueIsReadOnlyPropertyId:
            out->vt = VT_BOOL; out->boolVal = (node.state & UI_A11Y_STATE_READONLY) ? VARIANT_TRUE : VARIANT_FALSE; break;
        case UIA_IsRequiredForFormPropertyId:
            out->vt = VT_BOOL; out->boolVal = (node.state & UI_A11Y_STATE_REQUIRED) ? VARIANT_TRUE : VARIANT_FALSE; break;
        case UIA_IsOffscreenPropertyId:
            out->vt = VT_BOOL; out->boolVal = (node.state & UI_A11Y_STATE_HIDDEN) ? VARIANT_TRUE : VARIANT_FALSE; break;
        case UIA_IsControlElementPropertyId:
        case UIA_IsContentElementPropertyId:
            out->vt = VT_BOOL; out->boolVal = VARIANT_TRUE; break;
        case UIA_SelectionItemIsSelectedPropertyId:
            out->vt = VT_BOOL; out->boolVal = (node.state & UI_A11Y_STATE_SELECTED) ? VARIANT_TRUE : VARIANT_FALSE; break;
        case UIA_ToggleToggleStatePropertyId:
            out->vt = VT_I4; out->lVal = (node.state & UI_A11Y_STATE_CHECKED) ? ToggleState_On : ToggleState_Off; break;
        case UIA_RangeValueValuePropertyId:
            out->vt = VT_R8; out->dblVal = (double)node.value_now; break;
        case UIA_RangeValueMinimumPropertyId:
            out->vt = VT_R8; out->dblVal = (double)node.value_min; break;
        case UIA_RangeValueMaximumPropertyId:
            out->vt = VT_R8; out->dblVal = (double)node.value_max; break;
        case UIA_ValueValuePropertyId:
            out->vt = VT_BSTR; out->bstrVal = w32_a11y_utf8_bstr(node.value); break;
        case UIA_ExpandCollapseExpandCollapseStatePropertyId:
            out->vt = VT_I4; out->lVal = (node.state & UI_A11Y_STATE_EXPANDED)
                                              ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed; break;
        case UIA_BoundingRectanglePropertyId: {
            SAFEARRAYBOUND bound; bound.lLbound = 0; bound.cElements = 4;
            SAFEARRAY *rect = SafeArrayCreate(VT_R8, 1, &bound);
            if (!rect) return E_OUTOFMEMORY;
            double values[4];
            w32_a11y_screen_rect(element, &node, &values[0], &values[1], &values[2], &values[3]);
            for (LONG i = 0; i < 4; i++) {
                HRESULT hr = SafeArrayPutElement(rect, &i, &values[i]);
                if (FAILED(hr)) { SafeArrayDestroy(rect); return hr; }
            }
            out->vt = VT_ARRAY | VT_R8; out->parray = rect;
            break;
        }
        default:
            /* UIA requires VT_EMPTY for properties a provider does not expose. */
            break;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_get_host(IRawElementProviderSimple *self,
                                                      IRawElementProviderSimple **out) {
    if (!out) return E_POINTER;
    *out = NULL;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, simple, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node) || !element->window->hwnd)
        return UIA_E_ELEMENTNOTAVAILABLE;
    return UiaHostProviderFromHwnd(element->window->hwnd, out);
}

static int32_t w32_a11y_find_child(w32_a11y_node *element, bool last) {
    if (!element || !element->window || !element->window->ctx) return -1;
    uint32_t count = ui_accessibility_node_count(element->window->ctx);
    int32_t found = -1;
    for (uint32_t i = 0; i < count; i++) {
        ui_accessible_node node;
        if (!ui_accessibility_node_at(element->window->ctx, i, &node)) continue;
        if (node.parent_node_index == (element->is_root ? UINT32_MAX : element->node_index)) {
            found = (int32_t)node.node_index;
            if (!last) return found;
        }
    }
    return found;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_navigate(IRawElementProviderFragment *self,
                                                     enum NavigateDirection direction,
                                                     IRawElementProviderFragment **out) {
    if (!out) return E_POINTER;
    *out = NULL;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, fragment, self);
    ui_accessible_node current;
    if (!w32_a11y_current(element, &current)) return UIA_E_ELEMENTNOTAVAILABLE;
    int32_t target = -1;
    if (direction == NavigateDirection_Parent) {
        if (!element->is_root) {
            if (current.parent_node_index == UINT32_MAX) {
                w32_a11y_node *root = w32_a11y_get_root(element->window);
                if (!root) return E_OUTOFMEMORY;
                w32_a11y_addref_obj(root);
                *out = &root->fragment;
                return S_OK;
            }
            target = (int32_t)current.parent_node_index;
        }
    } else if (direction == NavigateDirection_FirstChild) {
        target = w32_a11y_find_child(element, false);
    } else if (direction == NavigateDirection_LastChild) {
        target = w32_a11y_find_child(element, true);
    } else if (direction == NavigateDirection_NextSibling ||
               direction == NavigateDirection_PreviousSibling) {
        uint32_t count = ui_accessibility_node_count(element->window->ctx);
        int32_t current_pos = -1;
        ui_accessible_node node;
        for (uint32_t i = 0; i < count; i++) {
            if (ui_accessibility_node_at(element->window->ctx, i, &node) &&
                node.node_index == element->node_index) { current_pos = (int32_t)i; break; }
        }
        if (current_pos >= 0) {
            if (direction == NavigateDirection_NextSibling) {
                for (uint32_t i = (uint32_t)current_pos + 1u; i < count; i++) {
                    if (ui_accessibility_node_at(element->window->ctx, i, &node) &&
                        node.parent_node_index == current.parent_node_index) { target = (int32_t)node.node_index; break; }
                }
            } else {
                for (int32_t i = current_pos - 1; i >= 0; i--) {
                    if (ui_accessibility_node_at(element->window->ctx, (uint32_t)i, &node) &&
                        node.parent_node_index == current.parent_node_index) { target = (int32_t)node.node_index; break; }
                }
            }
        }
    }
    if (target >= 0) {
        w32_a11y_node *child = w32_a11y_create(element->window, (uint32_t)target, false);
        if (!child) return E_OUTOFMEMORY;
        *out = &child->fragment;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_runtime_id(IRawElementProviderFragment *self,
                                                       SAFEARRAY **out) {
    if (!out) return E_POINTER;
    *out = NULL;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, fragment, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    SAFEARRAY *array = SafeArrayCreateVector(VT_I4, 0, 5);
    if (!array) return E_OUTOFMEMORY;
    uintptr_t hwnd = (uintptr_t)(element->window ? element->window->hwnd : NULL);
    LONG values[5] = { UiaAppendRuntimeId, (LONG)(hwnd & 0xffffffffu),
                       (LONG)((hwnd >> 32) & 0xffffffffu),
                       node.id ? (LONG)(node.id & 0xffffffffu) : (LONG)node.node_index,
                       (LONG)((node.id >> 32) & 0xffffffffu) };
    for (LONG i = 0; i < 5; i++) {
        HRESULT hr = SafeArrayPutElement(array, &i, &values[i]);
        if (FAILED(hr)) { SafeArrayDestroy(array); return hr; }
    }
    *out = array;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_bounding_rect(IRawElementProviderFragment *self,
                                                          struct UiaRect *out) {
    if (!out) return E_POINTER;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, fragment, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    double l, t, w, h;
    w32_a11y_screen_rect(element, &node, &l, &t, &w, &h);
    out->left = l; out->top = t; out->width = w; out->height = h;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_embedded_roots(IRawElementProviderFragment *self,
                                                           SAFEARRAY **out) {
    if (!out) return E_POINTER;
    *out = NULL;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, fragment, self);
    ui_accessible_node node;
    return w32_a11y_current(element, &node) ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_set_focus(IRawElementProviderFragment *self) {
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, fragment, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    if (!element->id) return UIA_E_ELEMENTNOTENABLED;
    w32_a11y_focus_host_window(element);
    return ui_accessibility_focus(element->window->ctx, element->id) ? S_OK : UIA_E_ELEMENTNOTENABLED;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_get_fragment_root(IRawElementProviderFragment *self,
                                                              IRawElementProviderFragmentRoot **out) {
    if (!out) return E_POINTER;
    *out = NULL;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, fragment, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    w32_a11y_node *root = w32_a11y_get_root(element->window);
    if (!root) return E_OUTOFMEMORY;
    w32_a11y_addref_obj(root);
    *out = &root->root;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_element_from_point(IRawElementProviderFragmentRoot *self,
                                                               double x, double y,
                                                               IRawElementProviderFragment **out) {
    if (!out) return E_POINTER;
    *out = NULL;
    w32_a11y_node *root = W32_A11Y_FROM_IFACE(w32_a11y_node, root, self);
    ui_accessible_node root_node;
    if (!w32_a11y_current(root, &root_node)) return UIA_E_ELEMENTNOTAVAILABLE;
    uint32_t count = ui_accessibility_node_count(root->window->ctx);
    int32_t best_raw = -1;
    double best_area = 1.0e300;
    for (uint32_t i = 0; i < count; i++) {
        ui_accessible_node node;
        if (!ui_accessibility_node_at(root->window->ctx, i, &node) ||
            (node.state & UI_A11Y_STATE_HIDDEN)) continue;
        double l, t, w, h;
        w32_a11y_screen_rect(root, &node, &l, &t, &w, &h);
        if (x >= l && x <= l + w && y >= t && y <= t + h && w * h < best_area) {
            best_area = w * h;
            best_raw = (int32_t)node.node_index;
        }
    }
    if (best_raw < 0) return S_OK;
    w32_a11y_node *found = w32_a11y_create(root->window, (uint32_t)best_raw, false);
    if (!found) return E_OUTOFMEMORY;
    *out = &found->fragment;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_get_focus(IRawElementProviderFragmentRoot *self,
                                                       IRawElementProviderFragment **out) {
    if (!out) return E_POINTER;
    *out = NULL;
    w32_a11y_node *root = W32_A11Y_FROM_IFACE(w32_a11y_node, root, self);
    if (!root->window || !root->window->ctx) return UIA_E_ELEMENTNOTAVAILABLE;
    ui_accessible_node root_node;
    if (!w32_a11y_current(root, &root_node)) return UIA_E_ELEMENTNOTAVAILABLE;
    uint32_t count = ui_accessibility_node_count(root->window->ctx);
    for (uint32_t i = 0; i < count; i++) {
        ui_accessible_node node;
        if (ui_accessibility_node_at(root->window->ctx, i, &node) &&
            (node.state & UI_A11Y_STATE_FOCUSED)) {
            w32_a11y_node *focused = w32_a11y_create(root->window, node.node_index, false);
            if (!focused) return E_OUTOFMEMORY;
            *out = &focused->fragment;
            break;
        }
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_invoke(IInvokeProvider *self) {
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, invoke, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    if (!element->id) return UIA_E_ELEMENTNOTENABLED;
    w32_a11y_focus_host_window(element);
    return ui_accessibility_perform_action(element->window->ctx, element->id,
                                            UI_A11Y_ACTION_ACTIVATE, 0.0f) ? S_OK : UIA_E_ELEMENTNOTENABLED;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_value_set(IValueProvider *self, LPCWSTR value) {
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, value, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    if (!value || (node.state & (UI_A11Y_STATE_DISABLED | UI_A11Y_STATE_READONLY)) ||
        !w32_a11y_supports_value(node.role) || !element->id)
        return UIA_E_INVALIDOPERATION;
    int bytes = WideCharToMultiByte(CP_UTF8, 0, value, -1, NULL, 0, NULL, NULL);
    if (bytes <= 0) return E_INVALIDARG;
    char *utf8 = (char *)malloc((size_t)bytes);
    if (!utf8) return E_OUTOFMEMORY;
    int written = WideCharToMultiByte(CP_UTF8, 0, value, -1, utf8, bytes, NULL, NULL);
    w32_a11y_focus_host_window(element);
    bool queued = written > 0 && ui_accessibility_set_text(element->window->ctx, element->id, utf8);
    free(utf8);
    return queued ? S_OK : UIA_E_INVALIDOPERATION;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_value_get(IValueProvider *self, BSTR *out) {
    if (!out) return E_POINTER;
    *out = NULL;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, value, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    *out = w32_a11y_utf8_bstr(node.value);
    return *out ? S_OK : E_OUTOFMEMORY;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_value_readonly(IValueProvider *self, WINBOOL *out) {
    if (!out) return E_POINTER;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, value, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    *out = (node.state & UI_A11Y_STATE_READONLY) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_toggle(IToggleProvider *self) {
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, toggle, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    if (!element->id) return UIA_E_ELEMENTNOTENABLED;
    w32_a11y_focus_host_window(element);
    return ui_accessibility_perform_action(element->window->ctx, element->id,
                                            UI_A11Y_ACTION_ACTIVATE, 0.0f) ? S_OK : UIA_E_ELEMENTNOTENABLED;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_get_toggle_state(IToggleProvider *self,
                                                              enum ToggleState *out) {
    if (!out) return E_POINTER;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, toggle, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    *out = (node.state & UI_A11Y_STATE_CHECKED) ? ToggleState_On : ToggleState_Off;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_range_set(IRangeValueProvider *self, double value) {
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, range, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    if (node.role == UI_A11Y_ROLE_PROGRESS || (node.state & UI_A11Y_STATE_DISABLED))
        return UIA_E_INVALIDOPERATION;
    if (!(value >= (double)node.value_min && value <= (double)node.value_max))
        return E_INVALIDARG;
    if (!element->id || !element->window || !element->window->ctx) return UIA_E_INVALIDOPERATION;
    w32_a11y_focus_host_window(element);
    return ui_accessibility_perform_action(element->window->ctx, element->id,
                                            UI_A11Y_ACTION_SET_VALUE, (float)value)
             ? S_OK : UIA_E_INVALIDOPERATION;
}
static HRESULT STDMETHODCALLTYPE w32_a11y_range_value(IRangeValueProvider *self, double *out) {
    if (!out) return E_POINTER;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, range, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    *out = node.value_now; return S_OK;
}
static HRESULT STDMETHODCALLTYPE w32_a11y_range_readonly(IRangeValueProvider *self, WINBOOL *out) {
    if (!out) return E_POINTER;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, range, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    *out = (node.role == UI_A11Y_ROLE_PROGRESS || (node.state & (UI_A11Y_STATE_READONLY | UI_A11Y_STATE_DISABLED))) ? TRUE : FALSE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE w32_a11y_range_max(IRangeValueProvider *self, double *out) {
    if (!out) return E_POINTER;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, range, self);
    ui_accessible_node node; if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    *out = node.value_max; return S_OK;
}
static HRESULT STDMETHODCALLTYPE w32_a11y_range_min(IRangeValueProvider *self, double *out) {
    if (!out) return E_POINTER;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, range, self);
    ui_accessible_node node; if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    *out = node.value_min; return S_OK;
}
static HRESULT STDMETHODCALLTYPE w32_a11y_range_large(IRangeValueProvider *self, double *out) {
    if (!out) return E_POINTER;
    (void)self; *out = 0.0; return S_OK;
}
static HRESULT STDMETHODCALLTYPE w32_a11y_range_small(IRangeValueProvider *self, double *out) {
    if (!out) return E_POINTER;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, range, self);
    ui_accessible_node node; if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    *out = (double)(node.value_max - node.value_min) * 0.01; return S_OK;
}

static HRESULT STDMETHODCALLTYPE w32_a11y_expand(IExpandCollapseProvider *self) {
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, expand, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    if (node.state & UI_A11Y_STATE_EXPANDED) return S_OK;
    if (!element->id || !element->window || !element->window->ctx) return UIA_E_ELEMENTNOTENABLED;
    w32_a11y_focus_host_window(element);
    return ui_accessibility_perform_action(element->window->ctx, element->id,
                                            UI_A11Y_ACTION_ACTIVATE, 0.0f) ? S_OK : UIA_E_ELEMENTNOTENABLED;
}
static HRESULT STDMETHODCALLTYPE w32_a11y_collapse(IExpandCollapseProvider *self) {
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, expand, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    if (!(node.state & UI_A11Y_STATE_EXPANDED)) return S_OK;
    if (!element->id || !element->window || !element->window->ctx) return UIA_E_ELEMENTNOTENABLED;
    w32_a11y_focus_host_window(element);
    return ui_accessibility_perform_action(element->window->ctx, element->id,
                                            UI_A11Y_ACTION_ACTIVATE, 0.0f) ? S_OK : UIA_E_ELEMENTNOTENABLED;
}
static HRESULT STDMETHODCALLTYPE w32_a11y_expand_state(IExpandCollapseProvider *self,
                                                         enum ExpandCollapseState *out) {
    if (!out) return E_POINTER;
    w32_a11y_node *element = W32_A11Y_FROM_IFACE(w32_a11y_node, expand, self);
    ui_accessible_node node;
    if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
    *out = (node.state & UI_A11Y_STATE_EXPANDED) ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed;
    return S_OK;
}

static HRESULT w32_a11y_query(w32_a11y_node *element, REFIID iid, void **out) {
    if (!out) return E_POINTER;
    *out = NULL;
    if (!element) return E_NOINTERFACE;
    if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IRawElementProviderSimple)) {
        *out = &element->simple;
    } else if (IsEqualIID(iid, &IID_IRawElementProviderFragment)) {
        *out = &element->fragment;
    } else if (IsEqualIID(iid, &IID_IRawElementProviderFragmentRoot) && element->is_root) {
        *out = &element->root;
    } else {
        ui_accessible_node node;
        if (!w32_a11y_current(element, &node)) return UIA_E_ELEMENTNOTAVAILABLE;
        if (IsEqualIID(iid, &IID_IInvokeProvider) && w32_a11y_supports_invoke(node.role))
            *out = &element->invoke;
        else if (IsEqualIID(iid, &IID_IValueProvider) && w32_a11y_supports_value(node.role))
            *out = &element->value;
        else if (IsEqualIID(iid, &IID_IToggleProvider) && w32_a11y_supports_toggle(node.role))
            *out = &element->toggle;
        else if (IsEqualIID(iid, &IID_IRangeValueProvider) && w32_a11y_supports_range(node.role))
            *out = &element->range;
        else if (IsEqualIID(iid, &IID_IExpandCollapseProvider) && w32_a11y_supports_expand(node.role))
            *out = &element->expand;
        else return E_NOINTERFACE;
    }
    w32_a11y_addref_obj(element);
    return S_OK;
}

#define W32_A11Y_QI_WRAPPER(name_, iface_, field_) \
static HRESULT STDMETHODCALLTYPE name_(iface_ *self, REFIID iid, void **out) { \
    return w32_a11y_query(W32_A11Y_FROM_IFACE(w32_a11y_node, field_, self), iid, out); \
}
#define W32_A11Y_REF_WRAPPER(addname_, relname_, iface_, field_) \
static ULONG STDMETHODCALLTYPE addname_(iface_ *self) { \
    return w32_a11y_addref_obj(W32_A11Y_FROM_IFACE(w32_a11y_node, field_, self)); \
} \
static ULONG STDMETHODCALLTYPE relname_(iface_ *self) { \
    return w32_a11y_release_obj(W32_A11Y_FROM_IFACE(w32_a11y_node, field_, self)); \
}
W32_A11Y_QI_WRAPPER(w32_a11y_simple_qi, IRawElementProviderSimple, simple)
W32_A11Y_REF_WRAPPER(w32_a11y_simple_addref, w32_a11y_simple_release, IRawElementProviderSimple, simple)
W32_A11Y_QI_WRAPPER(w32_a11y_fragment_qi, IRawElementProviderFragment, fragment)
W32_A11Y_REF_WRAPPER(w32_a11y_fragment_addref, w32_a11y_fragment_release, IRawElementProviderFragment, fragment)
W32_A11Y_QI_WRAPPER(w32_a11y_root_qi, IRawElementProviderFragmentRoot, root)
W32_A11Y_REF_WRAPPER(w32_a11y_root_addref, w32_a11y_root_release, IRawElementProviderFragmentRoot, root)
W32_A11Y_QI_WRAPPER(w32_a11y_invoke_qi, IInvokeProvider, invoke)
W32_A11Y_REF_WRAPPER(w32_a11y_invoke_addref, w32_a11y_invoke_release, IInvokeProvider, invoke)
W32_A11Y_QI_WRAPPER(w32_a11y_value_qi, IValueProvider, value)
W32_A11Y_REF_WRAPPER(w32_a11y_value_addref, w32_a11y_value_release, IValueProvider, value)
W32_A11Y_QI_WRAPPER(w32_a11y_toggle_qi, IToggleProvider, toggle)
W32_A11Y_REF_WRAPPER(w32_a11y_toggle_addref, w32_a11y_toggle_release, IToggleProvider, toggle)
W32_A11Y_QI_WRAPPER(w32_a11y_range_qi, IRangeValueProvider, range)
W32_A11Y_REF_WRAPPER(w32_a11y_range_addref, w32_a11y_range_release, IRangeValueProvider, range)
W32_A11Y_QI_WRAPPER(w32_a11y_expand_qi, IExpandCollapseProvider, expand)
W32_A11Y_REF_WRAPPER(w32_a11y_expand_addref, w32_a11y_expand_release, IExpandCollapseProvider, expand)
#undef W32_A11Y_QI_WRAPPER
#undef W32_A11Y_REF_WRAPPER

static IRawElementProviderSimpleVtbl w32_a11y_simple_vtbl_full = {
    w32_a11y_simple_qi, w32_a11y_simple_addref, w32_a11y_simple_release,
    w32_a11y_get_options, w32_a11y_get_pattern, w32_a11y_get_property, w32_a11y_get_host
};
static IRawElementProviderFragmentVtbl w32_a11y_fragment_vtbl_full = {
    w32_a11y_fragment_qi, w32_a11y_fragment_addref, w32_a11y_fragment_release,
    w32_a11y_navigate, w32_a11y_runtime_id, w32_a11y_bounding_rect,
    w32_a11y_embedded_roots, w32_a11y_set_focus, w32_a11y_get_fragment_root
};
static IRawElementProviderFragmentRootVtbl w32_a11y_root_vtbl_full = {
    w32_a11y_root_qi, w32_a11y_root_addref, w32_a11y_root_release,
    w32_a11y_element_from_point, w32_a11y_get_focus
};
static IInvokeProviderVtbl w32_a11y_invoke_vtbl_full = {
    w32_a11y_invoke_qi, w32_a11y_invoke_addref, w32_a11y_invoke_release, w32_a11y_invoke
};
static IValueProviderVtbl w32_a11y_value_vtbl_full = {
    w32_a11y_value_qi, w32_a11y_value_addref, w32_a11y_value_release,
    w32_a11y_value_set, w32_a11y_value_get, w32_a11y_value_readonly
};
static IToggleProviderVtbl w32_a11y_toggle_vtbl_full = {
    w32_a11y_toggle_qi, w32_a11y_toggle_addref, w32_a11y_toggle_release,
    w32_a11y_toggle, w32_a11y_get_toggle_state
};
static IRangeValueProviderVtbl w32_a11y_range_vtbl_full = {
    w32_a11y_range_qi, w32_a11y_range_addref, w32_a11y_range_release,
    w32_a11y_range_set, w32_a11y_range_value, w32_a11y_range_readonly,
    w32_a11y_range_max, w32_a11y_range_min, w32_a11y_range_large, w32_a11y_range_small
};
static IExpandCollapseProviderVtbl w32_a11y_expand_vtbl_full = {
    w32_a11y_expand_qi, w32_a11y_expand_addref, w32_a11y_expand_release,
    w32_a11y_expand, w32_a11y_collapse, w32_a11y_expand_state
};

static uint64_t w32_a11y_hash_mix(uint64_t hash, uint64_t value) {
    hash ^= value;
    return hash * UINT64_C(1099511628211);
}

static void w32_a11y_raise_structure(w32_a11y_node *root) {
    if (!root) return;
    SAFEARRAY *runtime_id = NULL;
    if (FAILED(w32_a11y_runtime_id(&root->fragment, &runtime_id)) || !runtime_id) {
        (void)UiaRaiseStructureChangedEvent(&root->simple,
              StructureChangeType_ChildrenInvalidated, NULL, 0);
        return;
    }
    LONG *values = NULL;
    if (SUCCEEDED(SafeArrayAccessData(runtime_id, (void **)&values)) && values) {
        (void)UiaRaiseStructureChangedEvent(&root->simple,
              StructureChangeType_ChildrenInvalidated, (int *)values,
              (int)runtime_id->rgsabound[0].cElements);
        SafeArrayUnaccessData(runtime_id);
    }
    SafeArrayDestroy(runtime_id);
}

static uint64_t w32_a11y_hash_text(const char *text) {
    if (!text) return 0;
    uint64_t hash = UINT64_C(1469598103934665603);
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        hash ^= (uint64_t)*p;
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

static void w32_a11y_snapshot_free_entry(w32_a11y_snapshot *entry) {
    if (!entry) return;
    SysFreeString(entry->name);
    SysFreeString(entry->help);
    SysFreeString(entry->value);
    memset(entry, 0, sizeof(*entry));
}

static void w32_a11y_snapshot_clear(w32_window *window) {
    if (!window) return;
    w32_a11y_snapshot *snapshot = (w32_a11y_snapshot *)window->a11y_snapshot;
    for (uint32_t i = 0; snapshot && i < window->a11y_snapshot_capacity; i++)
        w32_a11y_snapshot_free_entry(&snapshot[i]);
    free(snapshot);
    window->a11y_snapshot = NULL;
    window->a11y_snapshot_count = 0;
    window->a11y_snapshot_capacity = 0;
}

static bool w32_a11y_snapshot_reserve(w32_window *window, uint32_t count) {
    if (!window) return false;
    uint32_t old_count = window->a11y_snapshot_count;
    uint32_t old_capacity = window->a11y_snapshot_capacity;
    w32_a11y_snapshot *snapshot = (w32_a11y_snapshot *)window->a11y_snapshot;
    if (count > old_capacity) {
        w32_a11y_snapshot *grown = (w32_a11y_snapshot *)realloc(
            snapshot, (size_t)count * sizeof(*snapshot));
        if (!grown) return false;
        memset(grown + old_capacity, 0,
               (size_t)(count - old_capacity) * sizeof(*grown));
        snapshot = grown;
        window->a11y_snapshot = snapshot;
        window->a11y_snapshot_capacity = count;
    }
    if (count < old_count && snapshot) {
        for (uint32_t i = count; i < old_count; i++)
            w32_a11y_snapshot_free_entry(&snapshot[i]);
    }
    window->a11y_snapshot_count = count;
    if (count == 0) {
        free(window->a11y_snapshot);
        window->a11y_snapshot = NULL;
        window->a11y_snapshot_capacity = 0;
    }
    return true;
}

static w32_a11y_node *w32_a11y_event_provider(w32_window *window, uint32_t raw,
                                                w32_a11y_node **provider) {
    if (!provider) return NULL;
    if (!*provider) *provider = w32_a11y_create(window, raw, false);
    return *provider;
}

static void w32_a11y_notify_bool(w32_window *window, uint32_t raw,
                                  w32_a11y_node **provider, PROPERTYID property,
                                  BOOL old_value, BOOL new_value) {
    if (old_value == new_value) return;
    w32_a11y_node *element = w32_a11y_event_provider(window, raw, provider);
    if (!element) return;
    VARIANT oldv, newv; VariantInit(&oldv); VariantInit(&newv);
    oldv.vt = newv.vt = VT_BOOL;
    oldv.boolVal = old_value ? VARIANT_TRUE : VARIANT_FALSE;
    newv.boolVal = new_value ? VARIANT_TRUE : VARIANT_FALSE;
    (void)UiaRaiseAutomationPropertyChangedEvent(&element->simple, property, oldv, newv);
}

static void w32_a11y_notify_i4(w32_window *window, uint32_t raw,
                                 w32_a11y_node **provider, PROPERTYID property,
                                 LONG old_value, LONG new_value) {
    if (old_value == new_value) return;
    w32_a11y_node *element = w32_a11y_event_provider(window, raw, provider);
    if (!element) return;
    VARIANT oldv, newv; VariantInit(&oldv); VariantInit(&newv);
    oldv.vt = newv.vt = VT_I4; oldv.lVal = old_value; newv.lVal = new_value;
    (void)UiaRaiseAutomationPropertyChangedEvent(&element->simple, property, oldv, newv);
}

static void w32_a11y_notify_r8(w32_window *window, uint32_t raw,
                                 w32_a11y_node **provider, PROPERTYID property,
                                 double old_value, double new_value) {
    if (old_value == new_value) return;
    w32_a11y_node *element = w32_a11y_event_provider(window, raw, provider);
    if (!element) return;
    VARIANT oldv, newv; VariantInit(&oldv); VariantInit(&newv);
    oldv.vt = newv.vt = VT_R8; oldv.dblVal = old_value; newv.dblVal = new_value;
    (void)UiaRaiseAutomationPropertyChangedEvent(&element->simple, property, oldv, newv);
}

static void w32_a11y_notify_bstr(w32_window *window, uint32_t raw,
                                   w32_a11y_node **provider, PROPERTYID property,
                                   BSTR old_value, BSTR new_value) {
    w32_a11y_node *element = w32_a11y_event_provider(window, raw, provider);
    if (!element) return;
    VARIANT oldv, newv; VariantInit(&oldv); VariantInit(&newv);
    oldv.vt = newv.vt = VT_BSTR;
    oldv.bstrVal = old_value ? SysAllocStringLen(old_value, SysStringLen(old_value)) : SysAllocString(L"");
    newv.bstrVal = new_value ? SysAllocStringLen(new_value, SysStringLen(new_value)) : SysAllocString(L"");
    if (oldv.bstrVal && newv.bstrVal)
        (void)UiaRaiseAutomationPropertyChangedEvent(&element->simple, property, oldv, newv);
    VariantClear(&oldv); VariantClear(&newv);
}

static void w32_a11y_snapshot_update_node(w32_window *window, uint32_t index,
                                            uint32_t old_count,
                                            const ui_accessible_node *node) {
    w32_a11y_snapshot *all = (w32_a11y_snapshot *)window->a11y_snapshot;
    if (!all || !node) return;
    w32_a11y_snapshot *old = &all[index];
    bool same = index < old_count && old->id == node->id &&
                old->role == node->role &&
                old->parent_node_index == node->parent_node_index &&
                (node->id != 0 || old->node_index == node->node_index);
    if (!same) {
        if (index < old_count) w32_a11y_snapshot_free_entry(old);
        old->id = node->id;
        old->node_index = node->node_index;
        old->parent_node_index = node->parent_node_index;
        old->role = node->role;
        old->state = node->state;
        old->name_hash = w32_a11y_hash_text(node->name);
        old->help_hash = w32_a11y_hash_text(node->description);
        old->value_hash = w32_a11y_hash_text(node->value);
        old->name = w32_a11y_utf8_bstr(node->name);
        old->help = w32_a11y_utf8_bstr(node->description);
        old->value = w32_a11y_utf8_bstr(node->value);
        old->value_min = node->value_min;
        old->value_max = node->value_max;
        old->value_now = node->value_now;
        return;
    }

    w32_a11y_node *provider = NULL;
    uint32_t previous_state = old->state;
    w32_a11y_notify_bool(window, node->node_index, &provider, UIA_IsEnabledPropertyId,
        (previous_state & UI_A11Y_STATE_DISABLED) == 0,
        (node->state & UI_A11Y_STATE_DISABLED) == 0);
    w32_a11y_notify_bool(window, node->node_index, &provider, UIA_IsKeyboardFocusablePropertyId,
        (previous_state & UI_A11Y_STATE_FOCUSABLE) != 0,
        (node->state & UI_A11Y_STATE_FOCUSABLE) != 0);
    w32_a11y_notify_bool(window, node->node_index, &provider, UIA_HasKeyboardFocusPropertyId,
        (previous_state & UI_A11Y_STATE_FOCUSED) != 0,
        (node->state & UI_A11Y_STATE_FOCUSED) != 0);
    w32_a11y_notify_bool(window, node->node_index, &provider, UIA_SelectionItemIsSelectedPropertyId,
        (previous_state & UI_A11Y_STATE_SELECTED) != 0,
        (node->state & UI_A11Y_STATE_SELECTED) != 0);
    w32_a11y_notify_bool(window, node->node_index, &provider, UIA_IsPasswordPropertyId,
        (previous_state & UI_A11Y_STATE_PROTECTED) != 0,
        (node->state & UI_A11Y_STATE_PROTECTED) != 0);
    w32_a11y_notify_bool(window, node->node_index, &provider, UIA_IsOffscreenPropertyId,
        (previous_state & UI_A11Y_STATE_HIDDEN) != 0,
        (node->state & UI_A11Y_STATE_HIDDEN) != 0);
    w32_a11y_notify_bool(window, node->node_index, &provider, UIA_IsRequiredForFormPropertyId,
        (previous_state & UI_A11Y_STATE_REQUIRED) != 0,
        (node->state & UI_A11Y_STATE_REQUIRED) != 0);
    w32_a11y_notify_bool(window, node->node_index, &provider, UIA_ValueIsReadOnlyPropertyId,
        (previous_state & UI_A11Y_STATE_READONLY) != 0,
        (node->state & UI_A11Y_STATE_READONLY) != 0);
    w32_a11y_notify_i4(window, node->node_index, &provider, UIA_ToggleToggleStatePropertyId,
        (previous_state & UI_A11Y_STATE_CHECKED) ? ToggleState_On : ToggleState_Off,
        (node->state & UI_A11Y_STATE_CHECKED) ? ToggleState_On : ToggleState_Off);
    w32_a11y_notify_i4(window, node->node_index, &provider,
        UIA_ExpandCollapseExpandCollapseStatePropertyId,
        (previous_state & UI_A11Y_STATE_EXPANDED) ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed,
        (node->state & UI_A11Y_STATE_EXPANDED) ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed);

    uint64_t name_hash = w32_a11y_hash_text(node->name);
    if (old->name_hash != name_hash) {
        BSTR name = w32_a11y_utf8_bstr(node->name);
        if (name) {
            w32_a11y_notify_bstr(window, node->node_index, &provider,
                                  UIA_NamePropertyId, old->name, name);
            SysFreeString(old->name); old->name = name; old->name_hash = name_hash;
        }
    }
    uint64_t help_hash = w32_a11y_hash_text(node->description);
    if (old->help_hash != help_hash) {
        BSTR help = w32_a11y_utf8_bstr(node->description);
        if (help) {
            w32_a11y_notify_bstr(window, node->node_index, &provider,
                                  UIA_HelpTextPropertyId, old->help, help);
            SysFreeString(old->help); old->help = help; old->help_hash = help_hash;
        }
    }
    uint64_t value_hash = w32_a11y_hash_text(node->value);
    if (old->value_hash != value_hash) {
        BSTR value = w32_a11y_utf8_bstr(node->value);
        if (value) {
            w32_a11y_notify_bstr(window, node->node_index, &provider,
                                  UIA_ValueValuePropertyId, old->value, value);
            SysFreeString(old->value); old->value = value; old->value_hash = value_hash;
        }
    }
    if (w32_a11y_supports_range(node->role)) {
        w32_a11y_notify_r8(window, node->node_index, &provider,
                            UIA_RangeValueValuePropertyId, old->value_now, node->value_now);
        w32_a11y_notify_r8(window, node->node_index, &provider,
                            UIA_RangeValueMinimumPropertyId, old->value_min, node->value_min);
        w32_a11y_notify_r8(window, node->node_index, &provider,
                            UIA_RangeValueMaximumPropertyId, old->value_max, node->value_max);
    }
    if (provider) (void)w32_a11y_release_obj(provider);
    old->id = node->id;
    old->node_index = node->node_index;
    old->parent_node_index = node->parent_node_index;
    old->role = node->role;
    old->state = node->state;
    old->value_min = node->value_min;
    old->value_max = node->value_max;
    old->value_now = node->value_now;
}

static void w32_a11y_after_frame(w32_window *window) {
    if (!window || !window->used || !window->ctx) return;
    uint32_t count = ui_accessibility_node_count(window->ctx);
    bool clients_listening = UiaClientsAreListening() != FALSE;
    bool have_snapshot = window->a11y_snapshot_valid;
    uint32_t old_snapshot_count = window->a11y_snapshot_count;
    if (!clients_listening) {
        w32_a11y_snapshot_clear(window);
        old_snapshot_count = 0;
    } else if (w32_a11y_snapshot_reserve(window, count)) {
        for (uint32_t i = 0; i < count; i++) {
            ui_accessible_node node;
            if (ui_accessibility_node_at(window->ctx, i, &node))
                w32_a11y_snapshot_update_node(window, i, old_snapshot_count, &node);
        }
    }

    uint64_t tree_hash = UINT64_C(1469598103934665603);
    ui_id focus_id = 0;
    uint32_t focus_node = UINT32_MAX;
    for (uint32_t i = 0; i < count; i++) {
        ui_accessible_node node;
        if (!ui_accessibility_node_at(window->ctx, i, &node)) continue;
        tree_hash = w32_a11y_hash_mix(tree_hash, (uint64_t)node.id);
        tree_hash = w32_a11y_hash_mix(tree_hash, (uint64_t)node.role);
        tree_hash = w32_a11y_hash_mix(tree_hash, (uint64_t)node.parent_node_index);
        tree_hash = w32_a11y_hash_mix(tree_hash, (uint64_t)node.node_index);
        if (node.state & UI_A11Y_STATE_FOCUSED) {
            focus_id = node.id;
            focus_node = node.node_index;
        }
    }
    bool structure_changed = have_snapshot && window->a11y_tree_hash != tree_hash;
    bool focus_changed = have_snapshot &&
                         (window->a11y_focus_id != focus_id ||
                          window->a11y_focus_node != focus_node);
    window->a11y_tree_hash = tree_hash;
    window->a11y_focus_id = focus_id;
    window->a11y_focus_node = focus_node;
    window->a11y_snapshot_valid = true;

    if (clients_listening && structure_changed) {
        w32_a11y_node *root = w32_a11y_get_root(window);
        w32_a11y_raise_structure(root);
    }
    if (clients_listening && focus_changed && focus_node != UINT32_MAX) {
        w32_a11y_node *focused = w32_a11y_create(window, focus_node, false);
        if (focused) {
            (void)UiaRaiseAutomationEvent(&focused->simple,
                                          UIA_AutomationFocusChangedEventId);
            (void)w32_a11y_release_obj(focused);
        }
    }
}

#endif /* VL_WIN32_A11Y_INC */
