# Pars Ofis Araçları (Qt 6 Widgets)

Ofis yazılımlarını listeleyen, arayan ve indirme kuyruğuna ekleyen bir masaüstü
uygulaması arayüzü. Önceki HTML prototipinin Qt 6 Widgets sürümüdür; Office Tool Plus
benzeri dağıtım, lisans ve araç sayfalarını içerir.

## Ekran görüntüleri

| Katalog | Koyu tema |
|---|---|
| ![Katalog](docs/screenshots/catalog-light.png) | ![Koyu tema](docs/screenshots/catalog-dark.png) |

| Dağıtım | ISO indir |
|---|---|
| ![Dağıtım](docs/screenshots/deploy-light.png) | ![ISO](docs/screenshots/iso-light.png) |

| Lisanslar | Ayarlar |
|---|---|
| ![Lisanslar](docs/screenshots/licenses-light.png) | ![Ayarlar](docs/screenshots/settings-light.png) |

## Özellikler

- **Katalog:** 12 ofis programı, 3 kategori, Türkçe karakterlere toleranslı arama,
  sıralama, program detayı ve gerçek indirme kuyruğu (HTTP, duraklat / sürdür / iptal).
  Doğrudan kurulum bağlantısı olan programlar (LibreOffice, Notepad++, PDF24, SumatraPDF)
  gerçekten indirilir; diğerlerinde resmi indirme sayfası açılır.
- **Dağıtım oluştur:** Office ürünü ve uygulamaları, 32/64-bit mimari, güncelleme
  kanalı, dil ve kurulum seçenekleri; canlı üretilen `configuration.xml`.
  XML'i panoya kopyalama, dosyaya kaydetme, ISO hazırlık klasörü oluşturma ve
  kurulum paketlerini indirme kuyruğuna ekleme.
- **Lisanslar:** lisans kayıtlarını listeleme, maskeli ürün anahtarı ekleme,
  KMS sunucusu tanımlama ve kayıt kaldırma (örnek verilerle).
- **Araçlar:** SHA-256 dosya doğrulama (GUI iş parçacığını bloke etmeden),
  tema seçimi, indirme klasörü, resmi Microsoft araçlarına bağlantılar ve
  uygulama ayarlarını sıfırlama.
- Açık/koyu tema, sistem teması takibi ve `QSettings` ile kalıcı pencere ayarları.
- `--snapshot <dir>` ile ekransız ortamda açık/koyu tema PNG çıktısı.

## Gereksinimler

- Qt 6.5 veya üzeri (Widgets, Svg, Concurrent)
- CMake 3.21+
- C++17 derleyicisi (MSVC, MinGW, GCC, Clang)
- İsteğe bağlı: Ninja

## Derleme

Qt kurulum dizinine göre `CMAKE_PREFIX_PATH` ver:

```bash
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/path/to/Qt/6.x/<kit>
cmake --build build
```

Windows'ta Qt path'i örneğin `C:/Qt/6.8.2/msvc2022_64` olur. Derleyici yoksa
Qt Online Installer veya `aqtinstall` ile kurulabilir.

Çalıştırma:

```bash
./build/ofisindirici
```

## Görsel kontrol (ekransız)

Uygulama kendi penceresini PNG olarak çizer; Qt kurulu bir makinede:

```bash
QT_QPA_PLATFORM=offscreen ./build/ofisindirici --snapshot shots
QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=2 ./build/ofisindirici --snapshot shots@2x
```

`shots/` altında açık ve koyu temanın görüntüleri oluşur. İndirme paneli görünsün
diye snapshot modu örnek indirmeler ekler.

## Yapı

| Dosya | İçerik |
|---|---|
| `src/Theme.{h,cpp}` | Token tablosu (açık/koyu), `QPalette`, `@token` → QSS dönüşümü, sistem teması takibi |
| `resources/theme.qss` | Tek uygulama stil sayfası; her kontrolün hover/pressed/focus/disabled durumu |
| `src/Icons.{h,cpp}` | Tema rengiyle boyanan SVG `QIconEngine` |
| `src/Program.h`, `src/ProgramModel.{h,cpp}` | Program verisi, model ve Türkçe karakterlere toleranslı filtre proxy'si |
| `src/ProgramDelegate.{h,cpp}` | Liste satırlarını çizen delegate (monogram, ad, üretici, lisans) |
| `src/DetailPane.{h,cpp}` | Seçili programın detayları ve indirme / resmi site eylemleri |
| `src/DownloadRow.{h,cpp}` | İndirme kuyruğundaki satır: ilerleme, duraklat, iptal |
| `src/DeployPage.{h,cpp}` | Office dağıtım yapılandırması ve XML üretimi |
| `src/LicensePage.{h,cpp}` | Lisans listesi, anahtar ve KMS yönetimi |
| `src/ToolsPage.{h,cpp}` | SHA-256 doğrulama, tema, klasörler ve resmi araçlar |
| `src/Ui.h` | Sayfaların paylaştığı küçük widget kurucuları |
| `src/MainWindow.{h,cpp}` | Gezinme, katalog, sayfa yığını ve indirme paneli |
| `src/Snapshot.{h,cpp}` | `--snapshot <dir>` ile açık/koyu tema PNG çıktısı |

## Notlar

- İndirmeler gerçektir: `DownloadManager` (`QNetworkAccessManager`) ile HTTP üzerinden
  indirilir, `İndirilenler/Ofis Indirici` klasörüne kaydedilir. Duraklat/sürdür HTTP Range
  isteği kullanır, iptal yarım dosyayı siler.
- `--fetch <url>` başsız indirme kontrolü yapar: URL’i indirip çıkar.
- Lisans sayfası örnek verilerle çalışır; gerçek Office lisanslarını okumaz veya
  etkinleştirme yapmaz. Yalnızca sahip olduğun lisansları yönet.
- Dağıtım ve ISO sayfaları gerçek `configuration.xml` üretir; indirilebilen doğrudan dosya
  Microsoft Office Deployment Tool (setup.exe)’dir. Office kurulum dosyaları
  `setup.exe /download configuration.xml`, ISO ise `oscdimg` ile oluşturulur.
- Program listesi `ProgramModel` kurucusundaki `m_programs` dizisinden düzenlenir;
  doğrudan indirme bağlantıları `downloadUrlFor()` içindedir.
- Tema seçimi ve pencere geometrisi `QSettings` ile saklanır.

## Lisans

MIT lisansı ile yayınlanmıştır; ayrıntılar için [LICENSE](LICENSE) dosyasına bak.
Program adları ve logolar ilgili sahiplerinin ticari markalarıdır.
