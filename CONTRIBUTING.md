# Katkı Rehberi / Contributing

## Gereksinimler

- Qt 6.5 veya üzeri (Widgets, Svg, Concurrent, Network, Test)
- CMake 3.21+, Ninja
- C++17 derleyicisi (MSVC veya MinGW)

## Derleme ve test

```bash
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/path/to/Qt/6.x/<kit>
cmake --build build
ctest --test-dir build --output-on-failure
```

Arayüzü gözle kontrol etmek için:

```bash
QT_QPA_PLATFORM=offscreen ./build/ParsOfisAraclari.exe --snapshot shots
```

`shots` klasörüne açık ve koyu temada tüm sayfaların PNG'leri yazılır.

## Kod kuralları

- Renkler yalnızca `Theme` token'larından gelir; QSS'te ham renk, C++'ta `setStyleSheet` yok.
- Kullanıcıya görünen her metin `tr()` ile yazılır; İngilizce karşılığı `resources/i18n/en_*.txt` dosyasına eklenir.
- Yerleşim `setGeometry`/`move` yerine düzenlerle (layout) yapılır.
- Sinyaller fonksiyon sözdizimiyle bağlanır: `connect(sender, &Sender::signal, context, functor)`.
- Yeni davranış için `tests/` altına Qt Test testi ekleyin; testler `ctest` ile çalışır.

## Sürüm yayınlama

1. Sürümü güncelleyin: `CMakeLists.txt` (`project(... VERSION ...)`) - C++ kodu ve exe sürüm bilgisi
   buradan üretilir; `packaging/installer.iss` (`AppVersion`) ve README'deki paket adları ayrıca elle güncellenir.
2. Derleyin, `deploy` klasörünü `windeployqt` ile hazırlayın.
3. Setup: `iscc /DPayloadDir="<dağıtım>" /DOutputDir="<çıktı>" packaging/installer.iss`
4. Portable: dağıtım klasörünü `Pars-Ofis-Araclari-Portable-<sürüm>.zip` olarak sıkıştırın.
5. `git tag v<sürüm>` + `gh release create v<sürüm>` ile iki paketi yükleyin.
