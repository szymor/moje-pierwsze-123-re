# Moje pierwsze 1 2 3

**Wesoła nauka liczenia dla najmłodszych, znowu na współczesnych komputerach.**

*Moje pierwsze 1 2 3* to polska gra edukacyjna wydana w 1997 roku przez Optimus Nexus. Razem z sympatyczną małpką
dziecko wyrusza w podróż: idzie drogą, wspina się na drzewo i wznosi się aż do chmur. Po drodze rozwiązuje
24 zadania z liczenia. Całość jest po polsku, z lektorem, muzyką i kolorowymi animacjami.

Oryginał działał na Windows 95 i na dzisiejszych komputerach już się nie uruchamia. Ten projekt to nowa wersja
programu, dzięki której można w nią zagrać na współczesnym Windowsie i Linuksie.

| | |
|---|---|
| ![Ekran tytułowy](docs/screenshots/tytul.png) | ![Droga](docs/screenshots/droga.png) |
| Ekran tytułowy | Droga |
| ![Drzewo](docs/screenshots/drzewo.png) | ![Chmury](docs/screenshots/chmury.png) |
| Drzewo | Chmury |
| ![Zadanie 1](docs/screenshots/zadanie-01.png) | ![Zadanie 23](docs/screenshots/zadanie-23.png) |
| Zadanie 1: ile owoców jest na drzewie? | Zadanie 23: domino według liczby oczek |

## Czego uczy

- liczenia przedmiotów, aż do dwudziestu
- liczenia dziesiątkami i piątkami
- dodawania i odejmowania na konkretach: „ile odleciało?”, „ile odjechało?”
- porównywania: więcej, mniej, tyle samo
- rozpoznawania liczby oczek na kostce i na kostkach domina

Wszystkie polecenia czyta lektor, więc dziecko nie musi umieć czytać. Do gry wystarczy myszka.

## Co jest potrzebne

**Oryginalna płyta *Moje pierwsze 1 2 3*** albo jej obraz w pliku `.iso`. Ten program nie zawiera gry: obrazki,
głosy i muzyka należą do wydawcy, więc są wczytywane z twojej płyty. Jeśli masz płytę, a komputer nie ma napędu,
możesz raz zrobić jej obraz `.iso` na innym komputerze.

## Jak zacząć

1. Pobierz paczkę dla swojego systemu ze strony
   [Releases](https://github.com/szymor/moje-pierwsze-123-re/releases/tag/latest) i rozpakuj ją.
2. Włóż płytę do napędu albo połóż plik `.iso` obok programu.
3. Uruchom `mp123` (na Windowsie `mp123.exe`). Jeśli program sam nie znajdzie płyty, zapyta, gdzie ona jest.

Nie trzeba niczego instalować. Gra działa bez internetu, nie ma reklam i niczego nie wysyła. Postępy dziecka są
zapisywane tak jak w oryginale.

### Przydatne klawisze

| Klawisz | Działanie |
|---|---|
| Esc | Wyjście z zadania albo pominięcie filmu |
| Ctrl+S | Wyłączenie lub włączenie mowy i efektów |
| Ctrl+M | Wyłączenie lub włączenie muzyki |
| F11 | Pełny ekran albo okno |
| F10 | Wygładzanie obrazu |

## Dla programistów

Program jest napisany od nowa w C z użyciem SDL3, na podstawie dokładnego zbadania działania oryginału. Jak go
zbudować, przetestować i rozwijać, opisuje [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

## Licencja

Kod tego projektu jest na [licencji MIT](LICENSE). *Moje pierwsze 1 2 3* i cała zawartość gry należą do ich
właścicieli. Ten projekt jest niezależny i nie jest z nimi powiązany. Zrzuty ekranu pokazują grafikę © Optimus Nexus
w ramach prawa cytatu.
