# Blogger sitesi

`blogger-theme.xml`, Pars Ofis Araçları için Blogger uyumlu bir tema dosyasıdır. Blogger'ın tema biçimi (XML, `b:` etiketleri, `<b:skin>` CSS bölümü) kullanılır; ayrı bir sunucu gerekmez.

## Yükleme

1. Blogger'da ilgili blogu açın: https://www.blogger.com
2. **Tema** (Theme) menüsüne gidin.
3. Sağ üstteki tema menüsünden **Yedekle / Geri yükle** (Backup / Restore) seçin.
4. `blogger-theme.xml` dosyasını yükleyin.
5. Blog başlığı ve açıklaması, blogun **Ayarlar** bölümündeki ad ve açıklamadan gelir; üst bölümde görünür.

## İçeriği düzenleme

- Hero metni, özellik kartları, ekran görüntüleri ve alt bilgi doğrudan `blogger-theme.xml` içinde (HTML olarak) durur; dosyayı düzenleyip yeniden yükleyebilirsiniz.
- **Haberler** bölümü Blogger'ın Blog widget'ıdır: normal blog yazıları burada listelenir.
- Ekran görüntüleri ve uygulama ikonu GitHub deposundan (raw) yüklenir; depo dalı `main` olduğu sürece güncel kalır.
- İndirme düğmeleri her zaman en son sürüme (`releases/latest`) gider.

## Site simgesi (favicon)

Tema, sekme simgesi ve paylaşım görseli olarak uygulama ikonunu (`resources/icons/app.png`) GitHub'dan yükler. Blogger ayrıca kendi favicon ayarını da sunar: **Ayarlar > Site simgesi** bölümüne `resources/app.ico` dosyasını yüklemek, temadan bağımsız olarak tarayıcı sekmesinde aynı simgeyi gösterir.

## Dosyayı doğrulama

XML biçimini kontrol etmek için:

```powershell
[xml](Get-Content -Raw web\blogger-theme.xml) | Out-Null
```

Tema, Blogger'a yüklendiğinde doğrulanır; yükleme hatası olursa Blogger'ın hata mesajı hangi etiketin sorunlu olduğunu söyler.

## Notlar

- Blogger mobil görünümü ayrı bir tema olarak çalışır; blogun **Tema > Mobil** ayarlarını da kontrol edin.
- Yazı içerikleri `<data:post.body/>` ile basılır; HTML destekleyen normal Blogger yazılarıyla uyumludur.
- Tema Türkçe ana içerik ve bir İngilizce özet bölümü içerir.
