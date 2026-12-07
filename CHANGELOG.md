# 1.0.1 — poprawione wydanie

- Zawiera najnowszą poprawioną implementację anteny: pełne nazwy klastra i atrybutu,
  wymagane `write: true` oraz zakres 0–1.
- Odświeża Simple Descriptor endpointu, gdy lista klastrów zapamiętana przez Z2M jest nieaktualna.
- Testy używają rzeczywistej rejestracji klastra, metod odczytu/zapisu endpointu i ramek ZCL.
- Firmware i konwerter mają wspólną wersję 1.0.1; data kompilacji: 20261207.
- Wewnętrzny numer OTA: `16777729` (`0x01000201`). Umożliwia zwykłą aktualizację
  także urządzeń z wycofanym wydaniem 1.0.2.
- Wycofano poprzednie wydania i tagi 1.0.1 oraz 1.0.2; tag 1.0.1 wskazuje teraz tę poprawioną wersję.

Instalacja: podmień konwerter, uruchom Z2M ponownie, wykonaj Reconfigure i OTA.
Numer OTA jest oddzielnym, rosnącym licznikiem w `version.json`; nazwa firmware
w Z2M i wersja konwertera pozostają identyczne: 1.0.1.

# 1.0.0

- ID firmware (`swBuildId`): `1.0.0`.
- Data kompilacji (`dateCode`): `20261206` w opublikowanym obrazie.
- Firmware i konwerter mają wspólne źródło wersji w `version.json`.
- Konwerter odczytuje metadane Basic i aktualizuje informacje urządzenia w Z2M.
- OTA `0x01000000` umożliwia przejście z wcześniejszej wersji testowej 3.
- Dodano indeks OTA pobierający obraz z GitHub Releases.

## Instalacja

1. Zainstaluj konwerter `xiao-ledbar.mjs` z tego wydania w Z2M.
2. Udostępnij obraz przez dołączony indeks lokalny lub ustaw
   `ota.zigbee_ota_override_index_location` na
   `https://raw.githubusercontent.com/direk/xiao-c6-zigbee-ledbar/main/ota/index.github.json`.
3. W Z2M sprawdź aktualizacje OTA i uruchom aktualizację lampy.
4. Po aktualizacji wykonaj Reconfigure lub Re-interview, aby odświeżyć ID i datę firmware.

Wersja Basic appVersion wynosi 16 (8-bitowe kodowanie major/minor),
a pełna wersja tekstowa oraz wersja konwertera to 1.0.0.

## Weryfikacja

Kompilacja dla XIAO ESP32-C6 oraz testy metadanych firmware, zgodności wersji,
konwertera, indeksów i obrazu OTA. Transfer OTA w docelowej sieci Z2M
nie został jeszcze potwierdzony testem integracyjnym.
