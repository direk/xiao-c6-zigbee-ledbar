# xiao-c6-zigbee-ledbar

Ściemnialna lampa Zigbee 3.0 na Seeed Studio XIAO ESP32-C6, zasilana stale,
pracująca jako router. Pasek jednokolorowy jest sterowany przez MOSFET.
Nazwa modelu Zigbee i proponowana nazwa w Z2M: **xiao-ledbar**.

## Połączenia i zachowanie

- D0 = GPIO0: PWM 5 kHz, 12 bitów, aktywny stan wysoki, do wejścia sterownika MOSFET.
- GPIO15: wbudowana dioda aktywna stanem niskim; Identify miga nią co 250 ms.
- GPIO9: przycisk BOOT. Przytrzymanie przez 5 s usuwa sieć Zigbee i restartuje urządzenie.
- Przytrzymanie BOOT przez 2–5 s i puszczenie przywraca antenę `internal` bez kasowania sieci.
- Pasek i płytka wymagają wspólnej masy. Zasilanie paska prowadź przez jego zasilacz i MOSFET.
- Po restarcie wyjście zachowuje się według `power_on_behavior` (domyślnie `off`).
  Połączenie z zapisaną siecią jest odtwarzane.
- Identify nie zmienia jasności paska.

## Zigbee

Model: `xiao-ledbar`, producent: `DIY`. Endpoint **1**, profil HA `0x0104`,
typ Dimmable Light `0x0101`. Standardowe klastry serwerowe:

| Klaster | ID | Funkcja |
|---|---|---|
| Basic | 0x0000 | Model i producent |
| Identify | 0x0003 | Identyfikacja diodą |
| Groups | 0x0004 | Sterowanie grupą |
| Scenes | 0x0005 | Standardowy klaster biblioteki |
| On/Off | 0x0006 | Włączanie i wyłączanie |
| Level Control | 0x0008 | Jasność i polecenia ściemniania |
| OTA Upgrade (klient) | 0x0019 | Aktualizacja firmware przez Z2M |
| Ustawienia XIAO | 0xFC00 | Atrybut `0x0000` enum8: antena internal=0, external=1 |

On/Off i Level Control są dostępne na tym samym endpoincie, także dla komend
z urządzeń zbindowanych bezpośrednio. Obsługę komend i przejść realizuje stos Espressif.

## Zigbee2MQTT

1. Skopiuj `zigbee2mqtt/xiao-ledbar.mjs` do katalogu `external_converters` obok
   pliku `configuration.yaml` Z2M. Można też wkleić go w Settings → Dev console → External converters.
2. W Z2M od wersji 2.11 włącz `advanced.enable_external_js: true`.
3. Uruchom ponownie Z2M, włącz Permit join, następnie zasil płytkę.
   Jeśli płytka ma już inną sieć, przytrzymaj BOOT przez 5 s.
4. Nadaj urządzeniu friendly name `xiao-ledbar` w Z2M. Model firmware nie ustawia automatycznie tej nazwy.
5. Sprawdź State, Brightness i Identify w Exposes. Długość Identify ustawisz opcją urządzenia `identify_timeout` (domyślnie 3 s).

### Zachowanie po powrocie zasilania

Zaktualizuj konwerter `xiao-ledbar.mjs` w Z2M i przeładuj go / uruchom Z2M ponownie.
W Exposes pojawi się `power_on_behavior`, zapisywane w pamięci nieulotnej płytki:

| Wartość | Zachowanie |
|---|---|
| `off` | Zawsze wyłączona (domyślne) |
| `on` | Zawsze włączona z zapamiętaną jasnością |
| `previous` | Przywrócenie zapamiętanego włączenia/wyłączenia i jasności |
| `toggle` | Odwrócenie zapamiętanego stanu włączenia, z zapamiętaną jasnością |

Opcja korzysta ze standardowego atrybutu On/Off `StartUpOnOff` (`0x4003`).
Odtwarzanie działa lokalnie, także bez dostępnego koordynatora.
Stan włączenia i ustawienie trybu są zapisywane od razu po ich obsłużeniu w pętli
(tryb odczytywany co 50 ms). Zmiany jasności są zapisywane po 500 ms bez zmian,
a podczas długiego ściemniania co 5 s, aby ograniczyć zużycie pamięci flash.
Zanik zasilania w trakcie ściemniania może więc przywrócić ostatnią zapisaną jasność.
Reset BOOT usuwa także ustawienie trybu i zapamiętany stan.

Przykład na `zigbee2mqtt/xiao-ledbar/set`:

```json
{"power_on_behavior":"previous"}
```

Odczyt na `zigbee2mqtt/xiao-ledbar/get`:

```json
{"power_on_behavior":""}
```

### Antena internal/external

W Exposes wybierz `antenna`: **internal** (domyślne) lub **external**.
Wybór jest zapamiętywany po wyłączeniu zasilania. Przełączenie następuje po około
1 s, aby odpowiedź Zigbee zdążyła wrócić obecną anteną. Podczas OTA przełączenie
jest odroczone; wybrana antena będzie użyta najpóźniej po restarcie po aktualizacji.
Przed wyborem `external` podłącz antenę 2,4 GHz do złącza U.FL.
Nie ma automatycznego wykrywania anteny zewnętrznej.

Sterowanie RF: GPIO3=LOW włącza przełącznik; GPIO14=LOW wybiera antenę wewnętrzną,
GPIO14=HIGH zewnętrzną. Po resecie fabrycznym zawsze wybierana jest wewnętrzna.
Jeśli utracisz łączność po zmianie, przytrzymaj BOOT przez 2–5 s i puść:
wróci `internal`, a sieć i ustawienia lampy pozostaną zapisane.
Reset fabryczny i powrót anteny przyciskiem są blokowane podczas transferu OTA.

MQTT na `zigbee2mqtt/xiao-ledbar/set`:

```json
{"antenna":"internal"}
```

Odczyt na `zigbee2mqtt/xiao-ledbar/get`:

```json
{"antenna":""}
```

### Aktualizacje Zigbee OTA w Z2M

Firmware od wersji 3 ma klienta OTA (`0x0019`) na endpoincie 1.
Ta wersja została przygotowana do instalacji przez USB, ponieważ poprzednia nie
miała klienta OTA. Kolejne wersje można przesyłać bez kabla przez Zigbee.
Po zmianie listy klastrów odśwież interview urządzenia w Z2M (Re-interview),
zaktualizuj konwerter, następnie użyj zakładki OTA. Jeśli nowe klastry nie są
widoczne mimo re-interview, ponownie sparuj urządzenie.

`sh scripts/build.sh` generuje automatycznie:

- `ota/xiao-ledbar-00000003.ota` — obraz Zigbee OTA wersji 3 (aplikacja, bez bootloadera),
- `ota/index.json` — indeks z sumą SHA-512 i danymi dopasowania urządzenia.

Skopiuj cały katalog **ota** do katalogu danych Z2M obok `configuration.yaml`.
Ścieżki w indeksie odnoszą się do katalogu danych Z2M. Dodaj do konfiguracji
(połącz z istniejącą sekcją `ota`, jeżeli już ją masz):

```yaml
ota:
  zigbee_ota_override_index_location: ota/index.json
```

Uruchom Z2M ponownie. W zakładce OTA wybierz Check for updates, następnie Update.
Wgranie obrazu z tą samą wersją nie jest aktualizacją: jeżeli przez USB masz już
wersję 3, Z2M poprawnie zgłosi brak nowszej wersji. Przy następnej zmianie zwiększ
`LEDBAR_OTA_FILE_VERSION` i `LEDBAR_APP_VERSION` w `firmware/xiao_ledbar/version.h`,
zbuduj projekt i podmień katalog `ota` na hoście Z2M. Nie zwiększaj samego numeru
w indeksie — musi zgadzać się z nagłówkiem OTA i wersją aplikacji.

Alternatywnie w aktualnym Z2M można wskazać plik `.ota` przez okno uploadu OTA
lub przekazać lokalny indeks w żądaniu MQTT:

```text
zigbee2mqtt/bridge/request/device/ota_update/check
{"id":"xiao-ledbar","url":"ota/index.json"}

zigbee2mqtt/bridge/request/device/ota_update/update
{"id":"xiao-ledbar","url":"ota/index.json"}
```

To **prawdziwy transfer Zigbee**, bez Wi-Fi. Identyfikatory prywatnego projektu:
manufacturer `0xFFF1` (kod testowy), image type `0xC601`, hardware `0x0001`.
Nie zmieniaj tych identyfikatorów między aktualizacjami tej płytki.
Indeks ogranicza dopasowanie do modelu `xiao-ledbar`, producenta `DIY` i HW=1.
Obraz ma jeden subelement UpgradeImage i mieści się w partycji `0x140000` bajtów.
Nowa aplikacja zostaje potwierdzona dopiero po poprawnym uruchomieniu sprzętu i
stosu Zigbee; wcześniej działa mechanizm cofnięcia przy kolejnym restarcie.
Ustawienia anteny, zachowania po zasilaniu i sieć są zachowywane przez OTA.
Z2M może potrzebować kilku–kilkudziesięciu minut na przesłanie całego obrazu.

Przykłady MQTT na `zigbee2mqtt/xiao-ledbar/set`:

```json
{"state":"ON","brightness":127}
```
```json
{"brightness":200,"transition":2}
```
```json
{"identify":"identify"}
```

### Bezpośrednie bindowanie pilota

W Z2M otwórz **urządzenie pilota → Bind**. Źródłem jest endpoint pilota,
celem `xiao-ledbar`, endpoint **1**. Zbinduj **genOnOff** i **genLevelCtrl**.
Przy pilocie bateryjnym obudź go na czas operacji. To pilot przechowuje binding
wysyłanych komend; binding lampy do koordynatora służy raportowaniu stanu.
Pilot musi obsługiwać bezpośredni binding tych klastrów. Po bindowaniu sprawdź
On, Off, Toggle oraz przytrzymanie ściemniania i zatrzymanie (Move/Stop).

## Kompilacja i wgrywanie

Wymagane: [Arduino CLI](https://arduino.github.io/arduino-cli/latest/installation/)
w `PATH` oraz Python 3. Zweryfikowana wersja Arduino CLI: 1.6.0.
Skrypty używają też lokalnego `.tools/bin/arduino-cli`, jeśli istnieje.
Pakiet `esp32:esp32@3.3.7` i narzędzia są instalowane lokalnie w `.tools`
(pominięte w Git); URL indeksu zapisany jest w `arduino-cli.yaml`.

```sh
git clone https://github.com/direk/xiao-c6-zigbee-ledbar.git
cd xiao-c6-zigbee-ledbar
sh scripts/setup.sh
sh scripts/build.sh
sh scripts/flash.sh /dev/cu.usbmodem101
```

Podaj własny port szeregowy; na Linuksie może to być np. `/dev/ttyACM0`.

Ustawienia Arduino: XIAO ESP32C6, Zigbee ZCZR, partycje Zigbee ZCZR, USB CDC włączone.
Firmware i plik scalony do flashowania trafiają do `build/`.
Monitor USB: 115200 baud. Parametry pinów i PWM: `firmware/xiao_ledbar/config.h`.

## Źródła

- [Pinout Seeed](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/)
- [ZigbeeDimmableLight Espressif](https://docs.espressif.com/projects/arduino-esp32/en/latest/zigbee/ep_dimmable_light.html)
- [Konwertery zewnętrzne Z2M](https://www.zigbee2mqtt.io/advanced/more/external_converters.html)
- [Z2M: pliki i indeksy OTA](https://www.zigbee2mqtt.io/guide/usage/ota_updates.html)

## Testy i stan weryfikacji

Wersja 3 została skompilowana i wgrana przez USB na XIAO ESP32-C6FH4.
Wgrywarka potwierdziła sumy kontrolne, a log sprzętu — start z anteną `internal`,
klienta OTA wersji 3 i dołączenie do sieci Zigbee.

Testy lokalne wymagają kompilatora C++, Node.js i npm. Najpierw zbuduj firmware,
aby test OTA mógł porównać obraz z aplikacją w `build/`.

```sh
c++ -std=c++14 -Wall -Wextra -Werror tests/power_state_test.cpp -o /tmp/xiao-power-state-test
/tmp/xiao-power-state-test
npm install --prefix .tools/z2m-test --ignore-scripts --no-audit --no-fund zigbee-herdsman-converters@26.140.0
node tests/zigbee_test.mjs
```

Testy sprawdzają wszystkie tryby po zasilaniu, oba stany i poziomy 0–254,
odrzucanie niepoprawnego zapisu, konwerter, mapowanie atrybutów anteny,
schemat klastra i aktywne OTA. Parser zigbee-herdsman odczytuje indeks i obraz OTA,
weryfikuje SHA-512, identyfikatory, wersję, rozmiar i zgodność danych z aplikacją.

Pełny transfer radiowy OTA, antena zewnętrzna, bindowanie pilota, Identify,
przejścia jasności oraz fizyczny zanik zasilania w każdym trybie wymagają
próby w docelowej instalacji Z2M. Nie są jeszcze potwierdzone testem integracyjnym.
