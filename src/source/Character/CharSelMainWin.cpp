//*****************************************************************************
// File: CharSelMainWin.cpp
//*****************************************************************************

#include "stdafx.h"
#include "CharSelMainWin.h"
#include "Core/Input/Input.h"
#include "UI/Legacy/UIMng.h"
#include "Render/Models/ZzzBMD.h"
#include "Engine/Object/ZzzInfomation.h"
#include "Engine/Object/ZzzObject.h"
#include "Engine/Object/ZzzCharacter.h"
#include "Engine/Object/ZzzInterface.h"
#include "Guild/UIGuildInfo.h"
#include "Engine/Object/ZzzOpenData.h"
#include "Render/Textures/ZzzOpenglUtil.h"
#include "Network/Server/ServerListManager.h"
#include "I18N/All.h"
#include "Character/CharacterManager.h"

#include <algorithm>
#include <utility>

#include "Scenes/SceneCommon.h"

namespace
{
    constexpr int kCharacterSlotCount = 5;
    constexpr int kButtonSpacing = 1;
    constexpr int kInfoSpacing = 2;
    constexpr int kInfoOffsetY = 5;
    constexpr int kStatPanelBaseXOffset = 346;
    constexpr int kStatPanelOffsetY = 24;
    constexpr int kJobButtonsStartY = 131;
    constexpr int kRageFighterButtonsY = 246;
    constexpr int kSummonerRow = 3;
    constexpr int kActionButtonsRowOffsetY = 325;
    constexpr int kCancelButtonOffsetX = 400;
    constexpr int kInputSpriteOffsetY = 317;
    constexpr int kInputTextOffsetX = 78;
    constexpr int kInputTextOffsetY = 21;
    constexpr int kDescriptionSpriteOffsetY = 355;
    constexpr int kDecorOffsetX = 22;
    constexpr int kDecorOffsetY = 59;
    constexpr int kAccountBlockMsgX = 320;
    constexpr int kAccountBlockPrimaryY = 330;
    constexpr int kAccountBlockSecondaryY = 348;
    constexpr int kWindowAlpha = 143;
    constexpr int kInfoSpriteHeight = 21;
    constexpr int kListWidth = 170;
    constexpr int kListSlotHeight = 36;
    constexpr int kListSlotGap = 4;
    constexpr int kListTopY = 70;
    constexpr int kListRightMargin = 26;
    constexpr int kListVisibleRows = 4;
    constexpr int kScrollBarWidth = 8;

    int g_listScroll = 0;
    bool g_listDragging = false;

    int ListLeftX()
    {
        return 640 - kListWidth - kListRightMargin;
    }

    int ListHeight()
    {
        return kListVisibleRows * (kListSlotHeight + kListSlotGap) - kListSlotGap;
    }

    int MaxScroll()
    {
        return std::max(0, kCharacterSlotCount - kListVisibleRows);
    }

    int ListSlotTop(int row)
    {
        return kListTopY + row * (kListSlotHeight + kListSlotGap);
    }

    // returns character slot under the virtual mouse, or -1
    int ListSlotAtMouse()
    {
        const int left = ListLeftX();
        if (MouseX < left || MouseX > left + kListWidth)
            return -1;
        for (int row = 0; row < kListVisibleRows; ++row)
        {
            const int top = ListSlotTop(row);
            if (MouseY >= top && MouseY < top + kListSlotHeight)
            {
                const int slot = g_listScroll + row;
                return slot < kCharacterSlotCount ? slot : -1;
            }
        }
        return -1;
    }

    bool MouseInScrollBar()
    {
        const int x = ListLeftX() + kListWidth + 4;
        return MouseX >= x && MouseX <= x + kScrollBarWidth
            && MouseY >= kListTopY && MouseY <= kListTopY + ListHeight();
    }

    bool MouseInList()
    {
        const int left = ListLeftX();
        return MouseX >= left && MouseX <= left + kListWidth + 4 + kScrollBarWidth
            && MouseY >= kListTopY && MouseY <= kListTopY + ListHeight();
    }

    void UpdateListScroll(bool lbtnDown, bool lbtnHeld)
    {
        const int maxScroll = MaxScroll();
        if (MouseInList() && MouseWheel != 0)
        {
            g_listScroll -= (MouseWheel > 0) ? 1 : -1;
            MouseWheel = 0;
        }
        if (lbtnDown && MouseInScrollBar())
            g_listDragging = true;
        if (!lbtnHeld)
            g_listDragging = false;
        if (g_listDragging && maxScroll > 0)
        {
            const float t = static_cast<float>(MouseY - kListTopY) / static_cast<float>(ListHeight());
            g_listScroll = static_cast<int>(t * (maxScroll + 1));
        }
        g_listScroll = std::clamp(g_listScroll, 0, maxScroll);
    }

    template <typename Predicate>
    bool AnyCharacter(Predicate&& predicate)
    {
        return std::any_of(
            CharactersClient,
            CharactersClient + kCharacterSlotCount,
            std::forward<Predicate>(predicate));
    }

    bool HasAccountBlockedCharacter()
    {
        return AnyCharacter([](const CHARACTER& character)
        {
            return character.Object.Live != 0
                && (character.CtlCode & CTLCODE_10ACCOUNT_BLOCKITEM);
        });
    }

    bool HasEmptyCharacterSlot()
    {
        return AnyCharacter([](const CHARACTER& character)
        {
            return character.Object.Live == 0;
        });
    }

    bool HasLiveCharacter()
    {
        return AnyCharacter([](const CHARACTER& character)
        {
            return character.Object.Live != 0;
        });
    }

    CHARACTER* GetSelectedCharacter()
    {
        if (SelectedHero < 0 || SelectedHero >= kCharacterSlotCount)
            return nullptr;
        return &CharactersClient[SelectedHero];
    }

    void RenderAccountBlockMessage()
    {
        g_pRenderText->SetTextColor(0, 0, 0, 255);
        g_pRenderText->SetBgColor(255, 255, 0, 128);
        g_pRenderText->RenderText(kAccountBlockMsgX, kAccountBlockPrimaryY, I18N::Game::ThisAccountIsItemBlocked, 0, 0, RT3_WRITE_CENTER);
        g_pRenderText->RenderText(kAccountBlockMsgX, kAccountBlockSecondaryY, I18N::Game::PleaseCheckOnHttpMuonlineWebzenComSite, 0, 0, RT3_WRITE_CENTER);
    }
}

CCharSelMainWin::CCharSelMainWin()
{
}

CCharSelMainWin::~CCharSelMainWin()
{
}

void CCharSelMainWin::Create()
{
    CInput& input = CInput::Instance();

    m_asprBack[CSMW_SPR_DECO].Create(189, 103, BITMAP_LOG_IN + 2);
    m_asprBack[CSMW_SPR_INFO].Create(
        input.GetScreenWidth() - 266, kInfoSpriteHeight);
    m_asprBack[CSMW_SPR_INFO].SetColor(0, 0, 0);
    m_asprBack[CSMW_SPR_INFO].SetAlpha(kWindowAlpha);

    m_aBtn[CSMW_BTN_CREATE].Create(54, 30, BITMAP_LOG_IN + 3, 4, 2, 1, 3);
    m_aBtn[CSMW_BTN_MENU].Create(54, 30, BITMAP_LOG_IN + 4, 3, 2, 1);
    m_aBtn[CSMW_BTN_CONNECT].Create(54, 30, BITMAP_LOG_IN + 5, 4, 2, 1, 3);
    m_aBtn[CSMW_BTN_DELETE].Create(54, 30, BITMAP_LOG_IN + 6, 4, 2, 1, 3);

    CWin::Create(
        m_aBtn[CSMW_BTN_MENU].GetWidth() * CSMW_BTN_MAX + m_asprBack[CSMW_SPR_INFO].GetWidth() + 6,
        m_aBtn[CSMW_BTN_MENU].GetHeight(), -2);

    for (int i = 0; i < CSMW_BTN_MAX; ++i)
        CWin::RegisterButton(&m_aBtn[i]);

    m_bAccountBlockItem = HasAccountBlockedCharacter();
}

void CCharSelMainWin::PreRelease()
{
    for (int i = 0; i < CSMW_SPR_MAX; ++i)
        m_asprBack[i].Release();
}

void CCharSelMainWin::SetPosition(int nXCoord, int nYCoord)
{
    CWin::SetPosition(nXCoord, nYCoord);

    const int buttonWidth = m_aBtn[CSMW_BTN_MENU].GetWidth();

    m_aBtn[CSMW_BTN_CREATE].SetPosition(nXCoord, nYCoord);
    m_aBtn[CSMW_BTN_MENU].SetPosition(nXCoord + buttonWidth + kButtonSpacing, nYCoord);

    const int infoX = m_aBtn[CSMW_BTN_MENU].GetXPos() + buttonWidth + kInfoSpacing;
    m_asprBack[CSMW_SPR_INFO].SetPosition(infoX, nYCoord + kInfoOffsetY);

    const int windowRightX = nXCoord + CWin::GetWidth();
    m_asprBack[CSMW_SPR_DECO].SetPosition(windowRightX - (m_asprBack[CSMW_SPR_DECO].GetWidth() - kDecorOffsetX), nYCoord - kDecorOffsetY);

    m_aBtn[CSMW_BTN_DELETE].SetPosition(windowRightX - buttonWidth, nYCoord);
    m_aBtn[CSMW_BTN_CONNECT].SetPosition(windowRightX - (buttonWidth * 2 + kButtonSpacing), nYCoord);
}

void CCharSelMainWin::Show(bool bShow)
{
    CWin::Show(bShow);

    for (auto& sprite : m_asprBack)
        sprite.Show(bShow);
    for (auto& button : m_aBtn)
        button.Show(bShow);
}

bool CCharSelMainWin::CursorInWin(int nArea)
{
    if (!CWin::m_bShow)
        return false;

    switch (nArea)
    {
    case WA_MOVE:
        return false;
    case WA_ALL:
        // a lista fica fora do retangulo da janela: sem isso o clique desativa a janela e nao seleciona
        if (MouseInList())
            return true;
        break;
    }

    return CWin::CursorInWin(nArea);
}

void CCharSelMainWin::UpdateDisplay()
{
    m_aBtn[CSMW_BTN_CREATE].SetEnable(HasEmptyCharacterSlot());

    const bool hasSelection = (SelectedHero > -1);
    m_aBtn[CSMW_BTN_CONNECT].SetEnable(hasSelection);
    m_aBtn[CSMW_BTN_DELETE].SetEnable(hasSelection);

    if (!HasLiveCharacter())
    {
        CUIMng& rUIMng = CUIMng::Instance();
        rUIMng.ShowWin(&rUIMng.m_CharMakeWin);
    }
}

void CCharSelMainWin::UpdateWhileActive(double dDeltaTick)
{
    CUIMng& uiManager = CUIMng::Instance();

    if (m_aBtn[CSMW_BTN_CONNECT].IsClick())
    {
        ::StartGame();
    }
    else if (m_aBtn[CSMW_BTN_MENU].IsClick())
    {
        uiManager.ShowWin(&uiManager.m_SysMenuWin);
        uiManager.SetSysMenuWinShow(true);
    }
    else if (m_aBtn[CSMW_BTN_CREATE].IsClick())
    {
        uiManager.ShowWin(&uiManager.m_CharMakeWin);
    }
    else if (m_aBtn[CSMW_BTN_DELETE].IsClick())
    {
        DeleteCharacter();
    }
    else
    {
        const bool down = CInput::Instance().IsLBtnDn();
        UpdateListScroll(down, CInput::Instance().IsLBtnHeldDn());
        if (down && !MouseInScrollBar())
        {
            const int slot = ListSlotAtMouse();
            if (slot >= 0 && CharactersClient[slot].Object.Live != 0)
            {
                SelectedHero = slot;
                UpdateDisplay();
            }
        }
    }
}

void CCharSelMainWin::RenderCharacterList()
{
    const int left = ListLeftX();
    const int hover = ListSlotAtMouse();

    ::DisableTexture();
    for (int row = 0; row < kListVisibleRows; ++row)
    {
        const int i = g_listScroll + row;
        if (i >= kCharacterSlotCount)
            break;
        const bool selected = (i == SelectedHero);
        const bool live = (CharactersClient[i].Object.Live != 0);
        const float top = static_cast<float>(ListSlotTop(row));
        const float alpha = !live ? 0.25f : (selected ? 0.8f : ((i == hover) ? 0.65f : 0.5f));
        ::RenderColor(static_cast<float>(left), top, static_cast<float>(kListWidth), static_cast<float>(kListSlotHeight), alpha, 1);
        ::EndRenderColor();
        if (live && selected)
        {
            ::RenderColor(static_cast<float>(left), top, static_cast<float>(kListWidth), static_cast<float>(kListSlotHeight), 0.15f, 0);
            ::EndRenderColor();
        }
    }
    // scrollbar track + thumb
    {
        const float x = static_cast<float>(left + kListWidth + 4);
        const float h = static_cast<float>(ListHeight());
        ::RenderColor(x, static_cast<float>(kListTopY), static_cast<float>(kScrollBarWidth), h, 0.6f, 1);
        ::EndRenderColor();
        const int maxScroll = MaxScroll();
        const float thumbH = maxScroll > 0 ? h / static_cast<float>(maxScroll + 1) : h;
        const float thumbY = static_cast<float>(kListTopY) + (maxScroll > 0 ? (h - thumbH) * g_listScroll / maxScroll : 0.f);
        ::RenderColor(x, thumbY, static_cast<float>(kScrollBarWidth), thumbH, 0.35f, 0);
        ::EndRenderColor();
    }
    ::EnableAlphaTest();
    ::glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    g_pRenderText->SetFont(g_hFixFont);
    g_pRenderText->SetBgColor(0);
    for (int row = 0; row < kListVisibleRows; ++row)
    {
        const int i = g_listScroll + row;
        if (i >= kCharacterSlotCount)
            break;
        const CHARACTER& ch = CharactersClient[i];
        if (ch.Object.Live == 0)
            continue;

        if (i == SelectedHero)
            g_pRenderText->SetTextColor(255, 210, 120, 255);
        else
            g_pRenderText->SetTextColor(255, 255, 255, 255);

        const int top = ListSlotTop(row);
        g_pRenderText->RenderText(left + 10, top + 5, ch.ID, 0, 0, RT3_SORT_LEFT);

        wchar_t info[96];
        swprintf_s(info, L"%s - Lv %d",
            gCharacterManager.GetCharacterClassText(static_cast<CLASS_TYPE>(ch.Class)),
            static_cast<int>(ch.Level));
        g_pRenderText->SetTextColor(200, 200, 200, 255);
        g_pRenderText->RenderText(left + 10, top + 19, info, 0, 0, RT3_SORT_LEFT);
    }
    g_pRenderText->SetTextColor(CLRDW_WHITE);
}

void CCharSelMainWin::RenderControls()
{
    for (auto& sprite : m_asprBack)
        sprite.Render();

    ::EnableAlphaTest();
    ::glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    g_pRenderText->SetFont(g_hFixFont);
    g_pRenderText->SetTextColor(CLRDW_WHITE);
    g_pRenderText->SetBgColor(0);

    RenderCharacterList();

    if (m_bAccountBlockItem)
        RenderAccountBlockMessage();

    CWin::RenderButtons();
}

void CCharSelMainWin::DeleteCharacter()
{
    CHARACTER* selected = GetSelectedCharacter();
    if (selected == nullptr)
        return;

    CUIMng& uiManager = CUIMng::Instance();

    if (selected->GuildStatus != G_NONE)
    {
        uiManager.PopUpMsgWin(MESSAGE_DELETE_CHARACTER_GUILDWARNING);
    }
    else if (selected->CtlCode & (CTLCODE_02BLOCKITEM | CTLCODE_10ACCOUNT_BLOCKITEM))
    {
        uiManager.PopUpMsgWin(MESSAGE_DELETE_CHARACTER_ID_BLOCK);
    }
    else
    {
        uiManager.PopUpMsgWin(MESSAGE_DELETE_CHARACTER_CONFIRM);
    }
}