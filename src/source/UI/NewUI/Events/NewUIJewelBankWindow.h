// NewUIJewelBankWindow.h: the jewel bank window (Continente MU).
// The bank itself lives on the server; this window only sends the chat commands
// /sacar and /depositar and shows the balance the server reports with /banco.
//////////////////////////////////////////////////////////////////////

#pragma once
#include "UI/NewUI/NewUIManager.h"

namespace SEASON3B
{
    class CNewUIJewelBankWindow : public CNewUIObj
    {
    public:
        static constexpr int JEWEL_COUNT = 7;

        CNewUIJewelBankWindow();
        virtual ~CNewUIJewelBankWindow();

        bool Create(CNewUIManager* pNewUIMng, int x, int y);
        void Release();

        bool UpdateMouseEvent() override;
        bool UpdateKeyEvent() override;
        bool Update() override;
        bool Render() override;
        float GetLayerDepth() override;

        /// Parses the server's "Banco de joias - Bless: N | Soul: N | ..." message.
        /// Returns true when the text was a bank balance (the window is then shown/refreshed).
        static bool ParseBalance(const wchar_t* text);

    private:
        static int s_counts[JEWEL_COUNT];

        CNewUIManager* m_pNewUIMng;
        POINT m_Pos;

        void SendCommand(const wchar_t* command) const;
        void Refresh() const;
    };
}
