# Pars Ofis Araçları

Microsoft Office dağıtımı, ofis yazılımlarını indirme ve kurma, lisans okuma ve
belge dönüştürme işlerini tek pencerede toplayan Windows masaüstü uygulaması.
Qt 6 Widgets ile C++17 üzerine yazıldı. Arayüz Türkçe ve İngilizce.

[Son sürümü indir](https://github.com/pars-sistem-yonetici/pars-ofis-araclari/releases/latest) ·
[Wiki](https://github.com/pars-sistem-yonetici/pars-ofis-araclari/wiki)

## Ekran görüntüleri

| Katalog | Dağıtım oluştur |
|---|---|
| ![Katalog](docs/screenshots/catalog.png) | ![Dağıtım oluştur](docs/screenshots/deploy.png) |

| ISO indir | Lisanslar |
|---|---|
| ![ISO indir](docs/screenshots/iso.png) | ![Lisanslar](docs/screenshots/licenses.png) |

| Araçlar | Ayarlar |
|---|---|
| ![Araçlar](docs/screenshots/tools.png) | ![Ayarlar](docs/screenshots/settings.png) |

## Özellikler

- **Katalog:** 29 program, dört kategori (Microsoft Office, Ofis Paketleri,
  PDF ve Belgeler, Yardımcı Araçlar). Türkçe karakterlere duyarlı arama, sıralama,
  program ayrıntıları ve kurulu sürüm rozetleri.
- **İndirme:** gerçek HTTP indirmeleri; ilerleme, duraklat, sürdür, iptal. Uygulama
  kapansa bile yarım kalan indirme kaldığı yerden devam eder. SHA-256 doğrulama,
  indirme geçmişi, toplu indirme.
- **Kurulum:** tek tek veya toplu olarak winget ile kurulum. İndir düğmesinin
  yanındaki **Sessiz kur** seçeneğiyle kurulum dosyası indirme bitince otomatik ve
  penceresiz kurulur (MSI, Inno Setup, NSIS, InstallShield, WiX Burn, Squirrel;
  tanınamazsa winget). Kurulum bitince sonuç bildirilir ve program katalogda
  **Yüklü** olarak işaretlenir. Özel program ekleme ve uzak JSON katalog desteği.
- **Office dağıtımı:** ürün, uygulama, mimari (32/64-bit), dil ve güncelleme kanalı
  seçimi; `configuration.xml` içe/dışa aktarma; profiller; Office Deployment Tool ile
  gerçek `/download` ve `/configure` işlemleri.
- **ISO:** kurulum dosyalarını indirip `oscdimg` ile ISO üretme.
- **Lisanslar (salt okunur):** `ospp.vbs` ile Office lisans durumu, kurulu Office
  sürümü ve güncelleme kanalı. KMS sunucusu için 1688 portu bağlantı testi.
  Office'ı ODT ile yerinde onarma ve güncelleme kanalını değiştirme (yalnızca
  Microsoft 365 abonelik ürünleri). Hiçbir lisansı etkinleştirmez veya değiştirmez.
- **Belge dönüştürme:** Word, Excel ve PowerPoint dosyalarını PDF'e çevirme
  (kurulu Office gerekir).
- **Uygulama:** açık/koyu tema, Türkçe/İngilizce arayüz (uygulamayı kapatmadan
  değişir), komut paleti, bildirimler, tek örnek çalışma, GitHub sürümlerinden güncelleme denetimi,
  ayar dışa/içe aktarma.

## İndirme

Sürüm sayfasından iki paketten birini seçin:

- `Pars-Ofis-Araclari-Setup-1.3.1.exe`: kurulum sihirbazı, başlat menüsü kısayolu,
  kaldırma kaydı. Kullanıcı bazlı kurulum, yönetici izni gerektirmez.
- `Pars-Ofis-Araclari-Portable-1.3.1.zip`: kurulum gerektirmeyen taşınabilir sürüm.
  Zip'i açıp `ParsOfisAraclari.exe` dosyasını çalıştırın.

## Gereksinimler

- Windows 10 veya 11 (64-bit)
- Office işlemleri için Microsoft Office (lisans ve belge dönüştürme) veya internet bağlantısı (indirme)
- ISO üretimi için Windows ADK içindeki `oscdimg` (isteğe bağlı)

## Derleme

Gereksinimler: Qt 6.5 veya üzeri (Widgets, Svg, Concurrent, Network), CMake 3.21+,
C++17 derleyicisi (MSVC veya MinGW) ve Ninja.

```bash
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/path/to/Qt/6.x/<kit>
cmake --build build
```

Qt kurulum yolu örneği: `C:/Qt/6.8.3/msvc2022_64`. MinGW ile derlerken Qt'nin
MinGW kitini ve eşleşen derleyici `bin` klasörünü `PATH` içine ekleyin.

Kurulum paketi için [Inno Setup 6](https://jrsoftware.org/isinfo.php) gerekir. Önce
uygulamayı `windeployqt` ile bir klasöre dağıtın, sonra:

```bash
iscc /DPayloadDir="<dağıtım klasörü>" /DOutputDir="<çıktı klasörü>" packaging/installer.iss
```

## Komut satırı

| Komut | Açıklama |
|---|---|
| `ParsOfisAraclari.exe --snapshot <klasör>` | Açık ve koyu tema ekran görüntülerini PNG olarak yazar |
| `ParsOfisAraclari.exe --fetch <url>` | Arayüz açmadan bir URL'yi indirir ve çıkar |
| `ParsOfisAraclari.exe --install-profile <dosya>` | JSON/INI kurulum profilini arayüz açmadan çalıştırır (RMM araçları için) |

### Kurulum profilleri

`--install-profile` ile bir JSON veya INI dosyası verilir; uygulama arayüz açmadan adımları sırayla çalıştırır ve 0 (başarılı) ya da 1 (hata) koduyla çıkar. Günlük varsayılan olarak `<profil>.log` dosyasına UTF-8 yazılır.

```json
{
  "download": ["Notepad++"],
  "winget": ["Microsoft.PowerToys", "7zip.7zip"],
  "office_xml": "C:\\config\\configuration.xml",
  "dry_run": false,
  "continue_on_error": false,
  "log": "C:\\logs\\kurulum.log"
}
```

| Anahtar | Anlamı |
|---|---|
| `download` | Katalogdaki program kimlikleri veya adları (virgülle) |
| `winget` | winget paket kimlikleri (sessiz kurulum) |
| `office_xml` | Office `configuration.xml` yolu; ODT ile indirilip kurulur |
| `dry_run` | `true` ise yalnızca çalıştırılacak komutlar günlüğe yazılır |
| `continue_on_error` | `true` ise bir adım başarısız olsa da devam edilir |
| `log` | Günlük dosyası yolu |

## Proje yapısı

| Dosya | İçerik |
|---|---|
| `src/MainWindow.*` | Gezinme, katalog, indirme paneli, komut paleti, kendi kendini güncelleme |
| `src/ProgramModel.*` | Program kataloğu, indirme bağlantıları, winget kimlikleri |
| `src/DownloadManager.*`, `src/DownloadRow.*` | İndirme motoru, Range ile devam, kuyruk satırları |
| `src/DeployPage.*`, `src/OfficeSetup.*`, `src/IsoPage.*`, `src/OfficeProducts.*` | Office dağıtımı, ODT, ISO |
| `src/LicensePage.*`, `src/InstalledApps.*`, `src/OfficeUtils.*` | Lisans okuma, kurulu uygulama tespiti |
| `src/ToolsPage.*`, `src/SettingsPage.*` | SHA-256, belge dönüştürme, resmi araçlar, ayarlar |
| `src/Theme.*`, `resources/theme.qss` | Açık/koyu tema ve stil |
| `src/Translations.*`, `resources/i18n/` | Türkçe/İngilizce metinler |
| `packaging/installer.iss` | Inno Setup kurulum betiği |

## Sınırlamalar

- Microsoft Office kurulum dosyaları birkaç GB'tır; ODT ile tam indirme ve kurulum
  her ortamda uçtan uca denenmemiştir.
- ISO üretimi, bu makinede bulunmayan Windows ADK `oscdimg` aracını gerektirir.
- Güncelleme denetimi GitHub'daki en son sürüme bakar. Yeni sürüm bulunduğunda Setup paketi indirilip GitHub'ın yayımladığı SHA-256 özetiyle doğrulanır ve sessiz kurulumla kurulur; taşınabilir sürümler için sürüm sayfası açılır.
- Office onarımı ve kanal değişikliği kurulu Office'i değiştirir; bu işlemler yalnızca kullanıcı düğmeye bastığında çalışır. Kanal değişikliği yalnızca Microsoft 365 abonelik ürünlerinde desteklenir.
- Office lisansları Microsoft hesabından yönetilir; bu uygulama lisans etkinleştirmez.

## English

Pars Ofis Araçları is a Windows desktop app that brings Microsoft Office deployment, downloading and installing office software, reading Office licence status and document conversion into one window. It is written in C++17 with Qt 6 Widgets, and the interface is available in Turkish and English.

### Features

- **Catalog:** 29 programs in four categories (Microsoft Office, Office suites, PDF and documents, Utilities), Turkish-tolerant search, sorting, details and installed badges. The **Installed** filter lists only what is on this computer, including Office ClickToRun products.
- **Downloads:** real HTTP downloads with progress, pause, resume and cancel; unfinished downloads continue after a restart. SHA-256 verification, download history and bulk download.
- **Installs:** per-program or bulk winget installs, plus a **Silent install** box next to the Download button: once the download finishes the installer runs without windows (MSI, Inno Setup, NSIS, InstallShield, WiX Burn, Squirrel; winget as a fallback). The result is reported and the program is marked as installed. Custom programs and a remote JSON catalog are supported.
- **Office deployment:** product, app, architecture, language and update channel selection; `configuration.xml` import/export; profiles; real ODT `/download` and `/configure`.
- **ISO:** download the installation files and build an ISO with `oscdimg`.
- **Licences (read-only):** Office licence status via `ospp.vbs`, installed Office version and update channel, KMS port 1688 connectivity test, in-place repair and update channel change through ODT (Microsoft 365 subscriptions only). It never activates or changes a licence.
- **Document conversion:** Word, Excel and PowerPoint to PDF using the installed Office.
- **App:** light/dark theme, Turkish/English UI without a restart, command palette, notifications, single instance, update checks from GitHub releases, settings import/export.

### Download

Pick one of the two packages on the release page:

- `Pars-Ofis-Araclari-Setup-1.3.1.exe`: installer with a Start menu shortcut and an uninstall entry; per-user, no administrator rights needed.
- `Pars-Ofis-Araclari-Portable-1.3.1.zip`: portable build; extract it and run `ParsOfisAraclari.exe`.

### Requirements

- Windows 10 or 11 (64-bit)
- Microsoft Office for licence and document conversion features, or an internet connection for downloads
- `oscdimg` from the Windows ADK for ISO creation (optional)

### Build

Requirements: Qt 6.5 or newer (Widgets, Svg, Concurrent, Network), CMake 3.21+, a C++17 compiler (MSVC or MinGW) and Ninja.

```bash
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/path/to/Qt/6.x/<kit>
cmake --build build
```

For the Setup package, deploy with `windeployqt` first, then run Inno Setup 6:

```bash
iscc /DPayloadDir="<deployment folder>" /DOutputDir="<output folder>" packaging/installer.iss
```

### Command line

| Command | Description |
|---|---|
| `ParsOfisAraclari.exe --snapshot <folder>` | Writes light and dark theme window snapshots as PNG |
| `ParsOfisAraclari.exe --fetch <url>` | Downloads a URL without opening the UI |
| `ParsOfisAraclari.exe --install-profile <file>` | Runs a JSON/INI install profile headlessly (for RMM tools) |

A profile example and the key table are in the Turkish section above and on the wiki's [Automation](https://github.com/pars-sistem-yonetici/pars-ofis-araclari/wiki/Automation) page.

### Limitations

- Office installation media is several GB; a full ODT download and install has not been tested end to end in every environment.
- ISO creation needs the Windows ADK `oscdimg` tool, which is not installed on this machine.
- Update checks use the latest GitHub release; the Setup package is verified against GitHub's SHA-256 digest before it runs.
- Office repair and channel changes modify the installed Office and only run when the user presses the button. Channel changes are supported only for Microsoft 365 subscriptions.
- Office licences are managed from your Microsoft account; this app does not activate licences.

## Lisans

MIT lisansı ile yayınlanmıştır; ayrıntılar için [LICENSE](LICENSE) dosyasına bakın.
Program adları ve logolar ilgili sahiplerinin ticari markalarıdır.
