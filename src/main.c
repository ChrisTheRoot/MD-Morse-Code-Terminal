#include <genesis.h> // żeby polecenia do Mega Drive'a działały

#define PSG_PORT_ADDR (*(volatile u8*)0xC00011) // Adres portu zapisu do układu dźwiękowego PSG

static void psgToneOn(u8 ch, u16 toneDivider, u8 volume) // Włącza ton na wskazanym kanale PSG
{
    ch &= 3; // Ogranicza numer kanału do zakresu 0..3
    toneDivider &= 0x03FF; // Maskuje dzielnik częstotliwości do 10 bitów
    volume &= 0x0F; // Maskuje głośność do 4 bitów

    // Częstotliwość (10-bitowy dzielnik)
    PSG_PORT_ADDR = (u8)(0x80 | (ch << 5) | (toneDivider & 0x0F)); // Wysyła pierwszy bajt komendy częstotliwości (4 młodsze bity)
    PSG_PORT_ADDR = (u8)((toneDivider >> 4) & 0x3F); // Wysyła drugi bajt komendy częstotliwości (6 starszych bitów)

    // Głośność (0 = najgłośniej, 15 = cisza)
    PSG_PORT_ADDR = (u8)(0x90 | (ch << 5) | volume); // Wysyła bajt ustawiający głośność kanału
}

static void psgMute(u8 ch) // Wycisza wskazany kanał PSG
{
    ch &= 3; // Ogranicza numer kanału do zakresu 0..3
    PSG_PORT_ADDR = (u8)(0x90 | (ch << 5) | 0x0F); // Ustawia głośność kanału na maksymalne wyciszenie (15)
}


int main(bool hard) // funkcja główna
{
    // Region check
    bool isPal = SYS_isPAL(); // Sprawdza, czy system działa w trybie PAL (TRUE) czy NTSC (FALSE)
    u16 dotFrames   = isPal ? 5  : 6; // Liczba klatek trwania kropki dla danego regionu
    u16 dashFrames  = isPal ? 15 : 18; // Liczba klatek trwania kreski dla danego regionu
    u16 gapFrames   = isPal ? 5  : 6; // Liczba klatek przerwy między znakami dla danego regionu
    u16 slashFrames = isPal ? 10 : 12; // Liczba klatek ciszy dla separatora '/'
    u16 blinkHalf   = isPal ? 25 : 30; // ~0.5s na stan kursora
    u16 dotDiv = isPal ? 139:140; // Dzielnik częstotliwości PSG dla kropki skompensowany pod region
    u16 dashDiv = isPal ? 208:210; // Dzielnik częstotliwości PSG dla kreski skompensowany pod region

    // Syntax: VDP_drawText("tekst", x, y);
    if (isPal){ // Wybiera wariant napisu regionu dla PAL
        VDP_drawText("PAL", 34, 0); // Rysuje etykietę PAL w prawym górnym rogu
    }
    else // Wybiera wariant napisu regionu dla NTSC
    {
        VDP_drawText("NTSC", 34, 0); // Rysuje etykietę NTSC w prawym górnym rogu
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
    char morseBuf[MAX_MORSE + 1] = {0}; // Bufor przechowujący wpisywany ciąg znaków Morse'a
    u16 morseLen = 0; // Zmienna przechowująca długość kodu Morse'a
    char playBuf[MAX_MORSE + 1] = {0}; // Bufor kopii sekwencji do odtwarzania dźwiękowego
    u16 playIndex = 0; // Bieżący indeks odtwarzanego symbolu w playBuf
    u16 playLen = 0; // Długość sekwencji zapisanej w playBuf
    u16 playTimer = 0; // Licznik klatek pozostałych do końca bieżącego stanu odtwarzania
    bool playGap = FALSE; // Flaga oznaczająca fazę przerwy po tonie (FALSE = ton/separator, TRUE = przerwa)
    while (1) // Główna pętla programu
    {
        u16 joy = JOY_readJoypad(JOY_1); // Zadeklarowanie zmiennej która będzie przechowywać sygnały z kontrolera
        u16 pressed = joy & ~prevJoy; // Wykrycie przycisków wciśniętych dopiero w tej klatce (żeby trzymanie nie powtarzało akcji)
                if (pressed & BUTTON_A) // Separator '/' tak jak B (.) i C (-)
        {
            if (morseLen < MAX_MORSE && line < 39) // Sprawdza limit bufora i szerokości ekranu
            {
                morseBuf[morseLen++] = '/'; // Dopisuje separator '/' i zwiększa długość bufora
                morseBuf[morseLen] = '\0'; // Utrzymuje terminator końca ciągu znaków
                VDP_drawText("/", line, row); // Rysowanie separatora '/' w kodzie Morse'a
                line++; // Przesuwa kolumnę kursora w prawo
            }
        }

        if (pressed & BUTTON_START) // Symulacja Enter + wypisanie bufora
        {
            VDP_drawText(" ", line, row); // Czyści znak kursora na bieżącej pozycji

            if (morseLen > 0) // Sprawdza, czy w buforze jest wpisany kod Morse'a
            {
                u16 echoRow = row + 1; // Wyznacza wiersz pod promptem do wypisania kopii wpisu
                if (echoRow <= 26) // Pilnuje, aby nie rysować poza widocznym obszarem wierszy
                {
                    VDP_drawText(morseBuf, 2, echoRow); // Wypisuje wpisany bufor Morse'a w kolejnym wierszu
                }
                row = echoRow + 1; // Przesuwa aktywny wiersz promptu za wypisany bufor
            }
            else // Gdy bufor jest pusty
            {
                row++; // Przesuwa aktywny wiersz promptu o jeden w dół
            }

            if (row > 26) // Sprawdza, czy osiągnięto dolną granicę ekranu
            {
                VDP_clearPlane(BG_A, TRUE); // Czyści całą płaszczyznę tła BG_A
                VDP_drawText("Mega Drive PC System", 1, 1); // Odtwarza nagłówek systemu po czyszczeniu ekranu
                VDP_drawText("65536 bytes of memory", 1, 2); // Odtwarza informację o pamięci po czyszczeniu ekranu
                VDP_drawText("Ready.", 1, 3); // Odtwarza komunikat gotowości po czyszczeniu ekranu
                if (isPal){ // Sprawdza region przed ponownym narysowaniem etykiety
                    VDP_drawText("PAL", 34, 0); // Odtwarza etykietę PAL po czyszczeniu ekranu
                }
                    else // Gałąź dla regionu NTSC
                {
                    VDP_drawText("NTSC", 34, 0); // Odtwarza etykietę NTSC po czyszczeniu ekranu
                }
                row = 4; // Resetuje wiersz promptu na początkowy
            }
            if (morseLen > 0) // Kopiuje niepusty bufor do kolejki odtwarzania
            {
                u16 i = 0; // Indeks kopiowania znaków
                while (i < morseLen && i < MAX_MORSE) // Kopiuje znaki w granicach bufora
                {
                    playBuf[i] = morseBuf[i]; // Kopiuje pojedynczy symbol do playBuf
                    i++; // Przechodzi do kolejnego znaku
                }
                playBuf[i] = '\0'; // Dodaje terminator końca ciągu w playBuf
                playLen = i; // Zapisuje długość bufora odtwarzania
                playIndex = 0; // Ustawia odtwarzanie od pierwszego symbolu
                playTimer = 1; // Start na następnej klatce
                playGap = FALSE; // Zaczyna cykl od odczytu symbolu, a nie przerwy
            }

            morseLen = 0; // Zeruje długość bufora wpisywania
            morseBuf[0] = '\0'; // Czyści bufor wpisywania jako pusty string
            line = 2; // Resetuje kolumnę wpisywania na początek linii
            prevLine = 2; // Synchronizuje poprzednią kolumnę kursora
            timer = 0; // Resetuje licznik migania kursora
            VDP_drawText(">", 1, row); // Rysuje znak zachęty w nowym wierszu
        }


        if (pressed & BUTTON_B) // Jeśli wciśnięty jest przycisk B w trybie bez burst
        {
            if (morseLen < MAX_MORSE && line < 39) // Sprawdza limit bufora i szerokości ekranu
            {
                morseBuf[morseLen++] = '.'; // Dopisuje kropkę do bufora i zwiększa jego długość
                morseBuf[morseLen] = '\0'; // Utrzymuje terminator końca ciągu znaków
                VDP_drawText(".", line, row); // Narysuj znak kropki obok poprzedniego znaku
                line++; // Zwiększ zmienną 'line' o jeden punkt
            }
        }

        if (pressed & BUTTON_C) // Jeśli wciśnięty jest przycisk C w trybie bez burst
        {
            if (morseLen < MAX_MORSE && line < 39) // Sprawdza limit bufora i szerokości ekranu
            {
                morseBuf[morseLen++] = '-'; // Dopisuje kreskę do bufora i zwiększa jego długość
                morseBuf[morseLen] = '\0'; // Utrzymuje terminator końca ciągu znaków
                VDP_drawText("-", line, row); // Narysuj znak kreski obok poprzedniego znaku
                line++; // Zwiększ zmienną 'line' o jeden punkt
            }
        }
        
        if (pressed & BUTTON_LEFT) // Przycisk dpad lewo zamaskowany jako Backspace
        {
            if (line > 2) // Nie cofaj przed kursorem
            {
                VDP_drawText(" ", line, row); // Usuwa kursor z bieżącej kolumny
                line--; // Zmniejsz zmienną 'line' o jeden punkt
                VDP_drawText(" ", line, row); // Nadpisz znak spacją
                if (morseLen > 0) // Sprawdza, czy jest znak do usunięcia z bufora
                {
                    morseLen--; // Zmniejsza długość bufora o jeden znak
                    morseBuf[morseLen] = '\0'; // Skraca ciąg znaków w buforze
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
        if (playIndex < playLen) // Sprawdza, czy w buforze odtwarzania pozostały symbole
        {
            if (playTimer > 0) // Jeśli licznik klatek jeszcze nie wygasł
            {
                playTimer--; // Odlicza jedną klatkę odtwarzania
            }

            if (playTimer == 0) // Gdy upłynął czas bieżącego kroku
            {
                if (!playGap) // Faza odtwarzania symbolu (nie przerwy)
                {
                    char sym = playBuf[playIndex]; // Pobiera aktualny symbol Morse'a
                    if (sym == '.') // Obsługa kropki
                    {
                        psgToneOn(0, dotDiv, 2); // Włącza ton kropki na kanale 0
                        playTimer = dotFrames;   // ~0.10s (NTSC)
                        playGap = TRUE; // Przełącza na fazę przerwy po kropce
                    }
                    else if (sym == '-') // Obsługa kreski
                    {
                        psgToneOn(0, dashDiv, 2); // Włącza ton kreski na kanale 0
                        playTimer = dashFrames;  // ~0.30s (NTSC)
                        playGap = TRUE; // Przełącza na fazę przerwy po kresce
                    }
                    else // '/' separator: krótka cisza
                    {
                        psgMute(0); // Wycisza kanał 0 na czas separatora
                        playTimer = slashFrames; // Ustawia czas ciszy dla separatora
                        playIndex++; // Przechodzi do następnego symbolu
                        playGap = FALSE; // Pozostawia stan bez fazy przerwy po tonie
                    }
                }
                else // Faza przerwy po kropce lub kresce
                {
                    psgMute(0); // Wycisza kanał 0 po zakończeniu dźwięku
                    playTimer = gapFrames; // Przerwa między znakami
                    playIndex++; // Przechodzi do następnego symbolu
                    playGap = FALSE; // Wraca do odczytu kolejnego symbolu
                }
            }
        }

        SYS_doVBlankProcess(); // Poczekaj na to aż klatka się narysuje (vblank) i wyślij zmiany wzgl. poprz. klatki do VDP
        prevJoy = joy; // Zapisz obecny stan przyciskow jako poprzedni dla następnej klatki
    }

    return 0; // Zwróć 0 jako kod zakończenia programu
}