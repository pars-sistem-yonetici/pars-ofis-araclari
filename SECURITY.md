# Güvenlik Politikası / Security Policy

## Desteklenen sürümler

Yalnızca [en son sürüm](https://github.com/pars-sistem-yonetici/pars-ofis-araclari/releases/latest) güvenlik düzeltmeleri alır.

## Güvenlik açığı bildirimi

Güvenlik açığını **herkese açık bir issue olarak açmayın**. Bunun yerine:

1. Deponun **Security** sekmesinden **Report a vulnerability** (özel bildirim) yolunu kullanın,
   ya da doğrudan bir maintainer'a ulaşın.
2. Bildirime şunları ekleyin: etkilenen sürüm, yeniden üretme adımları ve mümkünse etkisi.

Bildirimler en kısa sürede değerlendirilir; düzeltme yayınlanınca bildirim sahibiyle koordine edilerek açıklanır.

## Göz önünde bulundurulması gerekenler

- Uygulama indirdiği kurulum dosyalarını çalıştırır; indirmelerin SHA-256 doğrulaması ve ODT/setup imza kontrolleri güvenlik sınırının parçasıdır.
- Setup paketi şu an kod imzasızdır; Windows SmartScreen uyarısı beklenen bir durumdur.
- Uygulama hiçbir lisansı etkinleştirmez veya değiştirmez; lisans bilgileri salt okunur.

## Güvenli olmayan ama beklenen durumlar

- Yönetici izni istemleri (Office kurulumu/onarımı sırasında UAC)
- Üçüncü taraf kurulum dosyalarının (Microsoft dahil) kendi davranışları
- Proxy/kimlik bilgisi ayarlarının QSettings'te (kullanıcı profili) saklanması
