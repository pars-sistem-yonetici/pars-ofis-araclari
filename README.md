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

- `Pars-Ofis-Araclari-Setup-1.2.0.exe`: kurulum sihirbazı, başlat menüsü kısayolu,
  kaldırma kaydı. Kullanıcı bazlı kurulum, yönetici izni gerektirmez.
- `Pars-Ofis-Araclari-Portable-1.2.0.zip`: kurulum gerektirmeyen taşınabilir sürüm.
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

## English summary

Pars Ofis Araçları is a Windows desktop app (Qt 6 Widgets, C++17) for Microsoft Office
deployment, downloading and installing office software, reading Office license status
and converting documents to PDF. The UI is available in Turkish and English. Download
the Setup or Portable package from the
[latest release](https://github.com/pars-sistem-yonetici/pars-ofis-araclari/releases/latest).

## Lisans

MIT lisansı ile yayınlanmıştır; ayrıntılar için [LICENSE](LICENSE) dosyasına bakın.
Program adları ve logolar ilgili sahiplerinin ticari markalarıdır.
