// NewUIJewelBankWindow.cpp: the jewel bank window (Continente MU).
//////////////////////////////////////////////////////////////////////
#include "stdafx.h"
#include "UI/NewUI/Events/NewUIJewelBankWindow.h"
#include "UI/NewUI/NewUISystem.h"
#include "Engine/Object/ZzzCharacter.h"

using namespace SEASON3B;

namespace
{
    constexpr int kWidth = 330;
    constexpr int kRowHeight = 26;
    constexpr int kTop = 46;
    constexpr int kHeight = kTop + CNewUIJewelBankWindow::JEWEL_COUNT * kRowHeight + 42;

    // Name shown / name in the server's balance message / name accepted by the commands.
    struct JewelInfo
    {
        const wchar_t* label;
        const wchar_t* balanceKey;
        const wchar_t* command;
    };

    constexpr JewelInfo kJewels[CNewUIJewelBankWindow::JEWEL_COUNT] =
    {
        { L"Bless", L"Bless: ", L"bless" },
        { L"Soul", L"Soul: ", L"soul" },
        { L"Chaos", L"Chaos: ", L"chaos" },
        { L"Life", L"Life: ", L"life" },
        { L"Creation", L"Creation: ", L"creation" },
        { L"Guardian", L"Guardian: ", L"guardian" },
        { L"Harmony", L"Harmony: ", L"harmony" },
    };

    struct ButtonSpec
    {
        const wchar_t* text;
        const wchar_t* amount;
        int x;
        int width;
    };

    constexpr ButtonSpec kWithdrawButtons[] =
    {
        { L"1", L"1", 108, 28 },
        { L"10", L"10", 140, 30 },
        { L"20", L"20", 174, 30 },
        { L"30", L"30", 208, 30 },
        { L"Tudo", L"tudo", 242, 40 },
    };

    constexpr int kDepositX = 286;
    constexpr int kDepositWidth = 34;
    constexpr int kButtonHeight = 18;

    void Plate(int x, int y, int w, int h, float alpha, int flag)
    {
        ::RenderColor(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h), alpha, flag);
        ::EndRenderColor();
    }

    void Text(const wchar_t* text, int x, int y, int w, DWORD color, int sort)
    {
        g_pRenderText->SetFont(g_hFont);
        g_pRenderText->SetBgColor(0, 0, 0, 0);
        g_pRenderText->SetTextColor(color);
        g_pRenderText->RenderText(x, y, text, w, 0, sort);
    }

    // Texturas do estilo S8 (slots livres da cena de login; carregadas sob demanda dentro do jogo)
    constexpr int kTexButton = BITMAP_LOG_IN + 19; // botao laranja 36x80 (4 estados de 36x20) numa textura 64x128
    constexpr int kTexBack = BITMAP_LOG_IN + 20;   // fundo escuro 500x500 numa textura 512x512

    void EnsureTextures()
    {
        if (Bitmaps.FindTexture(kTexButton) == nullptr)
            ::LoadBitmap(L"Interface\\CS8_btn_mini.tga", kTexButton);
        if (Bitmaps.FindTexture(kTexBack) == nullptr)
            ::LoadBitmap(L"Interface\\CS8_bg500.tga", kTexBack);
    }

    // Draws a button plate and its label; returns true while the mouse is over it.
    bool Button(int x, int y, int w, int h, const wchar_t* label, bool enabled)
    {
        const bool hover = enabled && SEASON3B::CheckMouseIn(x, y, w, h);
        EnableAlphaTest();
        glColor4f(1.f, 1.f, 1.f, 1.f);
        const int frame = !enabled ? 3 : (hover ? 1 : 0);
        ::RenderBitmap(kTexButton, static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h),
            0.f, (20.f * frame) / 128.f, 36.f / 64.f, 20.f / 128.f);
        EnableAlphaTest();
        glColor4f(1.f, 1.f, 1.f, 1.f);
        Text(label, x, y + 4, w, enabled ? (hover ? 0xFFFFD200 : 0xFFFFFFFF) : 0xFF707070, RT3_SORT_CENTER);
        return hover;
    }
}

int CNewUIJewelBankWindow::s_counts[CNewUIJewelBankWindow::JEWEL_COUNT] = {};

CNewUIJewelBankWindow::CNewUIJewelBankWindow()
{
    m_pNewUIMng = nullptr;
    m_Pos.x = m_Pos.y = 0;
}

CNewUIJewelBankWindow::~CNewUIJewelBankWindow()
{
    Release();
}

bool CNewUIJewelBankWindow::Create(CNewUIManager* pNewUIMng, int x, int y)
{
    if (nullptr == pNewUIMng)
        return false;

    m_pNewUIMng = pNewUIMng;
    m_pNewUIMng->AddUIObj(SEASON3B::INTERFACE_JEWEL_BANK, this);
    m_Pos.x = x;
    m_Pos.y = y;
    Show(false);
    return true;
}

void CNewUIJewelBankWindow::Release()
{
    if (m_pNewUIMng)
    {
        m_pNewUIMng->RemoveUIObj(this);
        m_pNewUIMng = nullptr;
    }
}

bool CNewUIJewelBankWindow::ParseBalance(const wchar_t* text)
{
    static const wchar_t kPrefix[] = L"Banco de joias - ";
    if (text == nullptr || wcsncmp(text, kPrefix, wcslen(kPrefix)) != 0)
        return false;

    for (int i = 0; i < JEWEL_COUNT; ++i)
    {
        if (const wchar_t* at = wcsstr(text, kJewels[i].balanceKey))
        {
            s_counts[i] = _wtoi(at + wcslen(kJewels[i].balanceKey));
        }
    }

    if (g_pNewUISystem != nullptr && !g_pNewUISystem->IsVisible(SEASON3B::INTERFACE_JEWEL_BANK))
    {
        g_pNewUISystem->Show(SEASON3B::INTERFACE_JEWEL_BANK);
    }

    return true;
}

void CNewUIJewelBankWindow::SendCommand(const wchar_t* command) const
{
    if (Hero == nullptr)
        return;

    wchar_t buffer[64]{};
    wcsncpy_s(buffer, command, _TRUNCATE);
    SocketClient->ToGameServer()->SendPublicChatMessage(Hero->ID, buffer);
}

void CNewUIJewelBankWindow::Refresh() const
{
    SendCommand(L"/banco");
}

bool CNewUIJewelBankWindow::UpdateMouseEvent()
{
    if (!g_pNewUISystem->IsVisible(SEASON3B::INTERFACE_JEWEL_BANK))
        return true;

    if (!SEASON3B::CheckMouseIn(m_Pos.x, m_Pos.y, kWidth, kHeight))
        return true;

    if (SEASON3B::IsRelease(VK_LBUTTON))
    {
        // Close button (top-right corner).
        if (SEASON3B::CheckMouseIn(m_Pos.x + kWidth - 22, m_Pos.y + 6, 16, 16))
        {
            g_pNewUISystem->Hide(SEASON3B::INTERFACE_JEWEL_BANK);
            return false;
        }

        for (int i = 0; i < JEWEL_COUNT; ++i)
        {
            const int y = m_Pos.y + kTop + i * kRowHeight + 3;
            wchar_t command[64];

            for (const auto& b : kWithdrawButtons)
            {
                if (s_counts[i] > 0 && SEASON3B::CheckMouseIn(m_Pos.x + b.x, y, b.width, kButtonHeight))
                {
                    swprintf_s(command, L"/sacar %ls %ls", kJewels[i].command, b.amount);
                    SendCommand(command);
                    Refresh();
                    return false;
                }
            }

            if (SEASON3B::CheckMouseIn(m_Pos.x + kDepositX, y, kDepositWidth, kButtonHeight))
            {
                swprintf_s(command, L"/depositar %ls tudo", kJewels[i].command);
                SendCommand(command);
                Refresh();
                return false;
            }
        }

        // Deposit every jewel in the inventory.
        if (SEASON3B::CheckMouseIn(m_Pos.x + 10, m_Pos.y + kHeight - 30, kWidth - 20, 22))
        {
            SendCommand(L"/depositar todas tudo");
            Refresh();
            return false;
        }
    }

    // Swallow clicks over the window.
    if (SEASON3B::IsNone(VK_LBUTTON) == false)
        return false;

    return true;
}

bool CNewUIJewelBankWindow::UpdateKeyEvent()
{
    if (!g_pNewUISystem->IsVisible(SEASON3B::INTERFACE_JEWEL_BANK))
        return true;

    if (SEASON3B::IsPress(VK_ESCAPE))
    {
        g_pNewUISystem->Hide(SEASON3B::INTERFACE_JEWEL_BANK);
        return false;
    }

    return true;
}

bool CNewUIJewelBankWindow::Update()
{
    return true;
}

bool CNewUIJewelBankWindow::Render()
{
    EnableAlphaTest();
    glColor4f(1.f, 1.f, 1.f, 1.f);

    // Frame.
    EnsureTextures();
    EnableAlphaTest();
    glColor4f(0.85f, 0.85f, 0.85f, 1.f);
    ::RenderBitmap(kTexBack, static_cast<float>(m_Pos.x), static_cast<float>(m_Pos.y), static_cast<float>(kWidth), static_cast<float>(kHeight),
        0.f, 0.f, 500.f / 512.f, 500.f / 512.f);
    Plate(m_Pos.x, m_Pos.y, kWidth, 1, 0.4f, 0);
    Plate(m_Pos.x, m_Pos.y + kHeight - 1, kWidth, 1, 0.4f, 0);
    Plate(m_Pos.x, m_Pos.y, 1, kHeight, 0.4f, 0);
    Plate(m_Pos.x + kWidth - 1, m_Pos.y, 1, kHeight, 0.4f, 0);
    Plate(m_Pos.x, m_Pos.y + 28, kWidth, 1, 0.3f, 0);
    EnableAlphaTest();
    glColor4f(1.f, 1.f, 1.f, 1.f);

    Text(L"Banco de Joias", m_Pos.x, m_Pos.y + 9, kWidth, 0xFFFFD200, RT3_SORT_CENTER);
    Button(m_Pos.x + kWidth - 22, m_Pos.y + 6, 16, 16, L"X", true);

    Text(L"Joia", m_Pos.x + 12, m_Pos.y + 33, 60, 0xFFB0B0B0, RT3_SORT_LEFT);
    Text(L"Qtd", m_Pos.x + 62, m_Pos.y + 33, 40, 0xFFB0B0B0, RT3_SORT_LEFT);
    Text(L"Sacar", m_Pos.x + 108, m_Pos.y + 33, 174, 0xFFB0B0B0, RT3_SORT_LEFT);
    Text(L"Guardar", m_Pos.x + kDepositX - 6, m_Pos.y + 33, 50, 0xFFB0B0B0, RT3_SORT_LEFT);

    for (int i = 0; i < JEWEL_COUNT; ++i)
    {
        const int y = m_Pos.y + kTop + i * kRowHeight + 3;
        wchar_t count[24];
        swprintf_s(count, L"%d", s_counts[i]);
        Text(kJewels[i].label, m_Pos.x + 12, y + 4, 70, 0xFFFFFFFF, RT3_SORT_LEFT);
        Text(count, m_Pos.x + 62, y + 4, 44, s_counts[i] > 0 ? 0xFF7CFC00 : 0xFF909090, RT3_SORT_LEFT);

        for (const auto& b : kWithdrawButtons)
        {
            Button(m_Pos.x + b.x, y, b.width, kButtonHeight, b.text, s_counts[i] > 0);
        }

        Button(m_Pos.x + kDepositX, y, kDepositWidth, kButtonHeight, L"+", true);
    }

    Button(m_Pos.x + 10, m_Pos.y + kHeight - 30, kWidth - 20, 22, L"Guardar todas as joias do inventario", true);

    DisableAlphaBlend();
    return true;
}

float CNewUIJewelBankWindow::GetLayerDepth()
{
    return 3.4f;
}
