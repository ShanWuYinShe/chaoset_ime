// ChaosetTIP 预编辑分层显示属性（Windows TSF）：ITfDisplayAttributeProvider +
// ITfDisplayAttributeInfo + IEnumTfDisplayAttributeInfo 实现与合成范围属性应用。
//
// 视觉契约（docs/ui-parity.md「预编辑分层样式」）：
//   * 剩余拼音（未确认）：品牌蓝 #0066EB 文字 + 点状下划线（TF_LS_DOT, TF_ATTR_INPUT）；
//   * 已确认段：宿主默认正文色 + 品牌蓝实线下划线（TF_LS_SOLID, TF_ATTR_TARGET_CONVERTED）。
//
// 机制（Windows SDK msctf.idl + SampleIME DisplayAttribute.cpp）：
//   1. DllRegisterServer 已把本 TIP 注册到 GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER 类别
//      （tip_registration.cpp），TSF 据此 QI ChaosetTIP 的 ITfDisplayAttributeProvider；
//   2. 首次应用时经 ITfCategoryMgr::RegisterGUID 把两个自定义显示属性 GUID 换成
//      进程级 TfGuidAtom（GUID 值一经发布不可改）；
//   3. 对合成范围（ITfRange）设 GUID_PROP_ATTRIBUTE 属性为 VT_I4 atom；已确认段与
//      剩余拼音用 Clone+ShiftStart 拆成两段分别设不同 atom；
//   4. 提交/取消/外部终止前清除属性，避免样式残留到落盘正文。
//
// 本文件是 tip_*.cpp 之一，可 include tip.hpp；辅助声明见 tip_display.hpp。

#include "tip.hpp"
#include "tip_display.hpp"

#include <oleauto.h>

#include <new>

using namespace chaoset::win;

namespace {

// 自定义显示属性 GUID（uuidgen 生成；稳定契约：改动会让已注册 atom / 宿主缓存失配）。
const GUID kDisplayAttrInputGuid = {
    0x429c4cf9, 0x150a, 0x415b, {0x93, 0x4d, 0xbe, 0xe4, 0x4a, 0xec, 0x9f, 0x96}};
const GUID kDisplayAttrConvertedGuid = {
    0xc77af817, 0xc2b5, 0x48d7, {0x83, 0x84, 0x2d, 0x2f, 0x80, 0x36, 0xb7, 0x41}};

constexpr COLORREF kBrandBlue = RGB(0, 102, 235);  // #0066EB（三端品牌蓝）

TF_DA_COLOR colorRef(COLORREF cr) {
    TF_DA_COLOR c{};
    c.type = TF_CT_COLORREF;
    c.cr = cr;
    return c;
}

TF_DA_COLOR noneColor() {
    TF_DA_COLOR c{};
    c.type = TF_CT_NONE;
    c.nIndex = 0;
    return c;
}

TF_DISPLAYATTRIBUTE inputDisplayAttribute() {
    TF_DISPLAYATTRIBUTE da{};
    da.crText = colorRef(kBrandBlue);  // 未确认拼音：品牌蓝文字
    da.crBk = noneColor();
    da.lsStyle = TF_LS_DOT;            // 点状下划线：仍在组词中
    da.fBoldLine = FALSE;
    da.crLine = colorRef(kBrandBlue);
    da.bAttr = TF_ATTR_INPUT;
    return da;
}

TF_DISPLAYATTRIBUTE convertedDisplayAttribute() {
    TF_DISPLAYATTRIBUTE da{};
    da.crText = noneColor();           // 已确认段：跟随宿主默认正文色
    da.crBk = noneColor();
    da.lsStyle = TF_LS_SOLID;          // 实线下划线：已转换、等待整条落盘
    da.fBoldLine = FALSE;
    da.crLine = colorRef(kBrandBlue);
    da.bAttr = TF_ATTR_TARGET_CONVERTED;
    return da;
}

// ITfDisplayAttributeInfo：只读的内置显示属性。TSF 可能跨 TIP 生命周期持有指针，
// 用 DLL 存活计数 g_liveObjects 与 TIP 实例共用，防止本 DLL 被提前卸载。
class DisplayAttributeInfo final : public ITfDisplayAttributeInfo {
public:
    DisplayAttributeInfo(const GUID& guid, const wchar_t* description,
                         const TF_DISPLAYATTRIBUTE& attr)
        : guid_(guid), description_(description), attr_(attr) {
        InterlockedIncrement(&g_liveObjects);
    }
    ~DisplayAttributeInfo() { InterlockedDecrement(&g_liveObjects); }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (ppv == nullptr) return E_INVALIDARG;
        if (riid == IID_IUnknown || riid == IID_ITfDisplayAttributeInfo) {
            *ppv = static_cast<ITfDisplayAttributeInfo*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref_); }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG r = InterlockedDecrement(&ref_);
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE GetGUID(GUID* pguid) override {
        if (pguid == nullptr) return E_INVALIDARG;
        *pguid = guid_;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetDescription(BSTR* pbstrDesc) override {
        if (pbstrDesc == nullptr) return E_INVALIDARG;
        *pbstrDesc = SysAllocString(description_);
        return *pbstrDesc != nullptr ? S_OK : E_OUTOFMEMORY;
    }
    HRESULT STDMETHODCALLTYPE GetAttributeInfo(TF_DISPLAYATTRIBUTE* pda) override {
        if (pda == nullptr) return E_INVALIDARG;
        *pda = attr_;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetAttributeInfo(const TF_DISPLAYATTRIBUTE*) override {
        return E_NOTIMPL;  // 内置属性不可改
    }
    HRESULT STDMETHODCALLTYPE Reset() override { return S_OK; }

private:
    LONG ref_ = 1;
    const GUID guid_;
    const wchar_t* description_;
    const TF_DISPLAYATTRIBUTE attr_;
};

HRESULT createDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo** ppInfo) {
    if (ppInfo == nullptr) return E_INVALIDARG;
    *ppInfo = nullptr;
    if (IsEqualGUID(guid, kDisplayAttrInputGuid)) {
        *ppInfo = new (std::nothrow)
            DisplayAttributeInfo(kDisplayAttrInputGuid, L"Chaoset 输入法：未确认拼音",
                                 inputDisplayAttribute());
    } else if (IsEqualGUID(guid, kDisplayAttrConvertedGuid)) {
        *ppInfo = new (std::nothrow)
            DisplayAttributeInfo(kDisplayAttrConvertedGuid, L"Chaoset 输入法：已确认文本",
                                 convertedDisplayAttribute());
    } else {
        return E_INVALIDARG;
    }
    return *ppInfo != nullptr ? S_OK : E_OUTOFMEMORY;
}

// IEnumTfDisplayAttributeInfo：按序枚举两个内置属性。
class DisplayAttributeEnum final : public IEnumTfDisplayAttributeInfo {
public:
    explicit DisplayAttributeEnum(ULONG index = 0) : index_(index) {
        InterlockedIncrement(&g_liveObjects);
    }
    ~DisplayAttributeEnum() { InterlockedDecrement(&g_liveObjects); }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (ppv == nullptr) return E_INVALIDARG;
        if (riid == IID_IUnknown || riid == IID_IEnumTfDisplayAttributeInfo) {
            *ppv = static_cast<IEnumTfDisplayAttributeInfo*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref_); }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG r = InterlockedDecrement(&ref_);
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE Clone(IEnumTfDisplayAttributeInfo** ppEnum) override {
        if (ppEnum == nullptr) return E_INVALIDARG;
        auto* copy = new (std::nothrow) DisplayAttributeEnum(index_);
        if (copy == nullptr) {
            *ppEnum = nullptr;
            return E_OUTOFMEMORY;
        }
        *ppEnum = copy;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Next(ULONG ulCount, ITfDisplayAttributeInfo** rgInfo,
                                  ULONG* pcFetched) override {
        if (ulCount > 0 && rgInfo == nullptr) return E_INVALIDARG;
        ULONG fetched = 0;
        while (fetched < ulCount && index_ < 2) {
            ITfDisplayAttributeInfo* info = nullptr;
            const HRESULT hr = createDisplayAttributeInfo(
                index_ == 0 ? kDisplayAttrInputGuid : kDisplayAttrConvertedGuid, &info);
            if (FAILED(hr) || info == nullptr) {
                if (fetched == 0) {
                    if (pcFetched != nullptr) *pcFetched = 0;
                    return FAILED(hr) ? hr : E_OUTOFMEMORY;
                }
                break;
            }
            rgInfo[fetched++] = info;
            ++index_;
        }
        if (pcFetched != nullptr) *pcFetched = fetched;
        return fetched == ulCount ? S_OK : S_FALSE;
    }
    HRESULT STDMETHODCALLTYPE Reset() override {
        index_ = 0;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Skip(ULONG ulCount) override {
        const ULONG remaining = 2 - index_;
        index_ += ulCount < remaining ? ulCount : remaining;
        return ulCount <= remaining ? S_OK : S_FALSE;
    }

private:
    LONG ref_ = 1;
    ULONG index_;
};

// 进程级 atom 缓存：RegisterGUID 返回的 TfGuidAtom 对整个进程有效（与 TIP 实例/线程
// 无关），首次需要时注册一次即可；失败（非 COM 线程等）返回 0，预编辑退回宿主默认
// 样式，不影响文本提交。
struct DisplayAttributeAtoms {
    TfGuidAtom input = 0;
    TfGuidAtom converted = 0;
};

DisplayAttributeAtoms displayAttributeAtoms() {
    static const DisplayAttributeAtoms atoms = [] {
        DisplayAttributeAtoms a;
        ITfCategoryMgr* mgr = nullptr;
        if (FAILED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_ITfCategoryMgr, reinterpret_cast<void**>(&mgr))) ||
            mgr == nullptr) {
            return a;
        }
        mgr->RegisterGUID(kDisplayAttrInputGuid, &a.input);
        mgr->RegisterGUID(kDisplayAttrConvertedGuid, &a.converted);
        mgr->Release();
        return a;
    }();
    return atoms;
}

}  // namespace

// ITfDisplayAttributeProvider：TSF 依据 GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER 类别
// QI 到 ChaosetTIP 后调用（类别注册见 tip_registration.cpp）。
HRESULT STDMETHODCALLTYPE ChaosetTIP::EnumDisplayAttributeInfo(
    IEnumTfDisplayAttributeInfo** ppEnum) {
    if (ppEnum == nullptr) return E_INVALIDARG;
    auto* e = new (std::nothrow) DisplayAttributeEnum();
    if (e == nullptr) {
        *ppEnum = nullptr;
        return E_OUTOFMEMORY;
    }
    *ppEnum = e;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE ChaosetTIP::GetDisplayAttributeInfo(
    REFGUID guidInfo, ITfDisplayAttributeInfo** ppInfo) {
    return createDisplayAttributeInfo(guidInfo, ppInfo);
}

namespace chaoset::win {

void applyPreeditDisplayAttributes(ITfContext* ctx, TfEditCookie ec, ITfRange* range,
                                   std::size_t confirmedUnits, std::size_t totalUnits) {
    if (ctx == nullptr || range == nullptr || totalUnits == 0) return;
    if (confirmedUnits > totalUnits) confirmedUnits = totalUnits;
    const DisplayAttributeAtoms atoms = displayAttributeAtoms();
    if (atoms.input == 0 && atoms.converted == 0) return;
    ITfProperty* prop = nullptr;
    if (FAILED(ctx->GetProperty(GUID_PROP_ATTRIBUTE, &prop)) || prop == nullptr) return;
    const auto setAtom = [&](ITfRange* target, TfGuidAtom atom) {
        if (target == nullptr || atom == 0) return;
        VARIANT var;
        VariantInit(&var);
        var.vt = VT_I4;
        var.lVal = static_cast<LONG>(atom);
        prop->SetValue(ec, target, &var);
        VariantClear(&var);
    };
    const std::size_t inputUnits = totalUnits - confirmedUnits;
    if (inputUnits == 0) {
        setAtom(range, atoms.converted);  // 全是已确认段
    } else if (confirmedUnits == 0) {
        setAtom(range, atoms.input);  // 全是剩余拼音
    } else {
        setAtom(range, atoms.converted);  // 整段先标已确认
        ITfRange* suffix = nullptr;
        if (SUCCEEDED(range->Clone(&suffix)) && suffix != nullptr) {
            LONG shifted = 0;
            if (SUCCEEDED(suffix->ShiftStart(ec, static_cast<LONG>(confirmedUnits), &shifted,
                                             nullptr))) {
                setAtom(suffix, atoms.input);  // 拼音后缀覆盖成未确认样式
            }
            suffix->Release();
        }
    }
    prop->Release();
}

void clearPreeditDisplayAttributes(ITfContext* ctx, TfEditCookie ec, ITfRange* range) {
    if (range == nullptr) return;
    bool ownCtx = false;
    if (ctx == nullptr) {
        if (FAILED(range->GetContext(&ctx)) || ctx == nullptr) return;
        ownCtx = true;
    }
    ITfProperty* prop = nullptr;
    if (SUCCEEDED(ctx->GetProperty(GUID_PROP_ATTRIBUTE, &prop)) && prop != nullptr) {
        prop->Clear(ec, range);
        prop->Release();
    }
    if (ownCtx) ctx->Release();
}

}  // namespace chaoset::win
