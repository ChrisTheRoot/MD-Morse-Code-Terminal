#include <genesis.h> // żeby polecenia do Mega Drive'a działały

#define PSG_PORT_ADDR (*(volatile u8*)0xC00011)

static void psgToneOn(u8 ch, u16 toneDivider, u8 volume)
{
    ch &= 3;
    toneDivider &= 0x03FF;
    volume &= 0x0F;

    // Częstotliwość (10-bitowy dzielnik)
    PSG_PORT_ADDR = (u8)(0x80 | (ch << 5) | (toneDivider & 0x0F));
    PSG_PORT_ADDR = (u8)((toneDivider >> 4) & 0x3F);

    // Głośność (0 = najgłośniej, 15 = cisza)
    PSG_PORT_ADDR = (u8)(0x90 | (ch << 5) | volume);
}

static void psgMute(u8 ch)
{
    ch &= 3;
    PSG_PORT_ADDR = (u8)(0x90 | (ch << 5) | 0x0F);
}


int main(bool hard) // funkcja główna
{
    // Region check
    bool isPal = SYS_isPAL();
    u16 dotFrames   = isPal ? 5  : 6;
    u16 dashFrames  = isPal ? 15 : 18;
    u16 gapFrames   = isPal ? 5  : 6;
    u16 slashFrames = isPal ? 10 : 12;
    u16 blinkHalf   = isPal ? 25 : 30; // ~0.5s na stan kursora
    u16 dotDiv = isPal ? 139:140;
    u16 dashDiv = isPal ? 208:210;

    // Syntax: VDP_drawText("tekst", x, y);
    if (isPal){
        VDP_drawText("PAL", 34, 0);
    }
    else
    {
        VDP_drawText("NTSC", 34, 0);
    }
    VDP_drawText("Mega Drive PC System", 1, 1); // pisanie czystego tekstu do procesora graficznego VDP
    VDP_drawText("65536 bytes of memory", 1, 2); // pisanie czystego tekstu do procesora graficznego VDP
    VDP_drawText("Ready.", 1, 3); // pisanie czystego tekstu do procesora graficznego VDP
    VDP_drawText(">", 1, 4); // pisanie czystego tekstu do procesora graficznego VDP

    u16 timer = 0; // Zadeklarowanie zmiennej timer w formacie liczby 16-bitowej niepodpisanej i ustawienie jej na 0
    u16 line = 2; // Zadeklarowanie zmiennej, która będzie funkcjonować jako kolumna (x) dla wpisywanych liter (B i C) oraz cofania (LEFT)
    u16 prevLine = 2; // Zapamiętuje starą pozycję kursora
    u16 row = 4; // Aktualny wiersz promptu (Enter... przepraszam, START przesuwa w dół!)
    u16 prevJoy = 0; // Zadeklarowanie zmiennej do sprawdzania przycisków wciśniętych w poprzedniej klatce
    #define MAX_MORSE 37 // Kolumny 2-38 (ignoruje nadmiar poza ekranem H40)
    char morseBuf[MAX_MORSE + 1] = {0};
    u16 morseLen = 0; // Zmienna przechowująca długość kodu Morse'a
    char playBuf[MAX_MORSE + 1] = {0};
    u16 playIndex = 0;
    u16 playLen = 0;
    u16 playTimer = 0;
    bool playGap = FALSE;
    while (1) // Główna pętla programu
    {
        u16 joy = JOY_readJoypad(JOY_1); // Zadeklarowanie zmiennej która będzie przechowywać sygnały z kontrolera
        u16 pressed = joy & ~prevJoy; // Wykrycie przycisków wciśniętych dopiero w tej klatce (żeby trzymanie nie powtarzało akcji)
                if (pressed & BUTTON_A) // Separator '/' tak jak B (.) i C (-)
        {
            if (morseLen < MAX_MORSE && line < 39)
            {
                morseBuf[morseLen++] = '/';
                morseBuf[morseLen] = '\0';
                VDP_drawText("/", line, row); // Rysowanie separatora '/' w kodzie Morse'a
                line++;
            }
        }

        if (pressed & BUTTON_START) // Symulacja Enter + wypisanie bufora
        {
            VDP_drawText(" ", line, row);

            if (morseLen > 0)
            {
                u16 echoRow = row + 1;
                if (echoRow <= 26)
                {
                    VDP_drawText(morseBuf, 2, echoRow);
                }
                row = echoRow + 1;
            }
            else
            {
                row++;
            }

            if (row > 26)
            {
                VDP_clearPlane(BG_A, TRUE);
                VDP_drawText("Mega Drive PC System", 1, 1);
                VDP_drawText("65536 bytes of memory", 1, 2);
                VDP_drawText("Ready.", 1, 3);
                if (isPal){
                    VDP_drawText("PAL", 34, 0);
                }
                    else
                {
                    VDP_drawText("NTSC", 34, 0);
                }
                row = 4;
            }
            if (morseLen > 0)
            {
                u16 i = 0;
                while (i < morseLen && i < MAX_MORSE)
                {
                    playBuf[i] = morseBuf[i];
                    i++;
                }
                playBuf[i] = '\0';
                playLen = i;
                playIndex = 0;
                playTimer = 1; // Start na następnej klatce
                playGap = FALSE;
            }

            morseLen = 0;
            morseBuf[0] = '\0';
            line = 2;
            prevLine = 2;
            timer = 0;
            VDP_drawText(">", 1, row);
        }


        if (pressed & BUTTON_B) // Jeśli wciśnięty jest przycisk B w trybie bez burst
        {
            if (morseLen < MAX_MORSE && line < 39)
            {
                morseBuf[morseLen++] = '.';
                morseBuf[morseLen] = '\0';
                VDP_drawText(".", line, row); // Narysuj znak kropki obok poprzedniego znaku
                line++; // Zwiększ zmienną 'line' o jeden punkt
            }
        }

        if (pressed & BUTTON_C) // Jeśli wciśnięty jest przycisk C w trybie bez burst
        {
            if (morseLen < MAX_MORSE && line < 39)
            {
                morseBuf[morseLen++] = '-';
                morseBuf[morseLen] = '\0';
                VDP_drawText("-", line, row); // Narysuj znak kreski obok poprzedniego znaku
                line++; // Zwiększ zmienną 'line' o jeden punkt
            }
        }
        
        if (pressed & BUTTON_LEFT) // Przycisk dpad lewo zamaskowany jako Backspace
        {
            if (line > 2) // Nie cofaj przed kursorem
            {
                VDP_drawText(" ", line, row);
                line--; // Zmniejsz zmienną 'line' o jeden punkt
                VDP_drawText(" ", line, row); // Nadpisz znak spacją
                if (morseLen > 0)
                {
                    morseLen--;
                    morseBuf[morseLen] = '\0';
                }
            }
        }

        if (line < prevLine) // Jeśli kursor przesunął się w poziomie
        {
            VDP_drawText(" ", prevLine, row); // Wyczyść stare miejsce kursora
            prevLine = line; // Zaktualizuj zapamiętaną pozycję
            timer = 0; // Pokaż kursor od razu po ruchu
        }

        if (joy & BUTTON_A) // Jeśli wciśnięty jest przycisk A w trybie burst
        {
            VDP_drawText("_", line, row); // Wymuś widoczny kursor na pozycji line
        }
        else // W innym wypadku
        {
            timer++; // Zwiększenie zmiennej timer o jeden punkt, np. z 1 na 2 lub 6 na 7;
            if (timer < blinkHalf) // Jeśli zmienna timer jest mniejsza niż 30
            {
                VDP_drawText("_", line, row); // Napisz wirtualny prompt z widocznym kursorem 
            }
            else // W przeciwnym razie
            {
                VDP_drawText(" ", line, row); // Napisz wirtualny prompt z ukrytym kursorem
            }

            if (timer >= blinkHalf*2) // Jeśli zmienna timer jest większa lub równa niż 60
            {
                timer = 0; // Ustaw zmienną timer na 0 (tj. zresetuj ją)
            }
        }
        if (playIndex < playLen)
        {
            if (playTimer > 0)
            {
                playTimer--;
            }

            if (playTimer == 0)
            {
                if (!playGap)
                {
                    char sym = playBuf[playIndex];
                    if (sym == '.')
                    {
                        psgToneOn(0, dotDiv, 2);
                        playTimer = dotFrames;   // ~0.10s (NTSC)
                        playGap = TRUE;
                    }
                    else if (sym == '-')
                    {
                        psgToneOn(0, dashDiv, 2);
                        playTimer = dashFrames;  // ~0.30s (NTSC)
                        playGap = TRUE;
                    }
                    else // '/' separator: krótka cisza
                    {
                        psgMute(0);
                        playTimer = slashFrames;
                        playIndex++;
                        playGap = FALSE;
                    }
                }
                else
                {
                    psgMute(0);
                    playTimer = gapFrames; // Przerwa między znakami
                    playIndex++;
                    playGap = FALSE;
                }
            }
        }

        SYS_doVBlankProcess(); // Poczekaj na to aż klatka się narysuje (vblank) i wyślij zmiany wzgl. poprz. klatki do VDP
        prevJoy = joy; // Zapisz obecny stan przyciskow jako poprzedni dla następnej klatki
    }

    return 0; // Zwróć 0 jako kod zakończenia programu
}