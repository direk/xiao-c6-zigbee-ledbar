# 1.0.2

- Naprawiono brak właściwości `name` w definicji klastra ustawień i atrybutu anteny.
- Dodano wymagane `write: true` oraz zakres 0–1 do atrybutu anteny.
- Usuwa to błąd `has no input cluster xiaoLedbarSettings` również po udanym ponownym wywiadzie.
- Zastąpiono atrapę rejestracji klastra rzeczywistą implementacją zigbee-herdsman.
- Testy obejmują pełną konfigurację oraz prawdziwe kodowanie/dekodowanie ramek i odczyty/zapisy endpointu.
- Firmware i konwerter: 1.0.2; data kompilacji: 20261207; OTA: `0x01000200`.

Instalacja: podmień konwerter, uruchom Z2M ponownie i wykonaj Reconfigure.
Poprawiony konwerter działa także z firmware 1.0.1. Następnie wykonaj OTA do 1.0.2,
aby numery obu składników były zgodne. Sam ponowny wywiad nie naprawia starej definicji.
Testy nie obejmują fizycznego transferu radiowego do płytki użytkownika.

# 1.0.1

- Naprawiono konfigurację anteny przy nieaktualnej liście klastrów zapisanej w Z2M po OTA.
- Konwerter pobiera Simple Descriptor endpointu 1, jeżeli w pamięci Z2M brakuje klastra `0xFC00`.
- Odświeżony opis jest zapisywany przed konfiguracją anteny; rzeczywiście brakujący klaster nadal zgłasza błąd.
- Firmware i konwerter: 1.0.1; data kompilacji: 20261207; OTA: `0x01000100`.
- Dodano test regresji pełnej konfiguracji, który odtwarza błąd wersji 1.0.0.

Instalacja: podmień konwerter, uruchom Z2M ponownie, wykonaj Reconfigure i OTA
urządzenia do 1.0.1. Doraźnym rozwiązaniem dla 1.0.0 jest Re-interview.
Testy lokalne odtwarzają błąd i sprawdzają poprawkę; próba radiowa w docelowej
sieci użytkownika pozostaje do potwierdzenia.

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
