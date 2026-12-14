# M2 Deney Değerlendirmeleri

## Sayaç deneyi

Dört thread, kişi başı 100000 artırma yapmıştır.
Beklenen toplam 400000'dir.

Güvenli moddaki beş çalıştırmada da 400000 elde edilmiştir.
Kilitsiz modda güncellemeler kaybolmuştur. Ölçümler ve
okuma–artırma–yazma açıklaması race_results.md dosyasındadır.

## Filozoflar: bekleme ve adalet

Beş filozof ve kişi başı üç öğün ile yapılan örnek çalıştırmada,
ordered ve waiter yöntemlerinin ikisinde de herkes üç öğün yemiştir.

Ordered yönteminde filozofların en uzun beklemeleri:
P1: 0.006283 saniye
P2: 0.005031 saniye
P3: 0.002522 saniye
P4: 0.002520 saniye
P5: 0.010059 saniye

Waiter yönteminde filozofların en uzun beklemeleri:
P1: 0.006639 saniye
P2: 0.007547 saniye
P3: 0.007550 saniye
P4: 0.007104 saniye
P5: 0.006226 saniye

Bu örnekte waiter yöntemindeki bekleme süreleri birbirine daha
yakındır. Ancak tek çalıştırmadan genel bir adalet garantisi
çıkarılamaz. Süreler işletim sisteminin thread zamanlamasına
ve çalıştırma ortamına bağlıdır.

Ordered, çatalları artan numara sırasıyla alarak döngüsel
beklemeyi önler. Waiter, aynı anda çatal almaya çalışanları
n-1 kişiyle sınırlar.

Bu yöntemler kilitlenmeyi önlese de kullanılan mutex ve semafor
FIFO sırası garanti etmediğinden sınırsız bir çalıştırma için
aç kalmama garantisi ileri sürülmemektedir.

Naive örneğinde herkes bir çatal tutup diğerini beklemiştir.
Watchdog iki saniye ilerleme olmadığını tespit etmiş,
sahiplik ve bekleme bilgilerini yazdırmış ve program
çıkış kodu 2 ile kapanmıştır.

## Smokers: neden kilitlenmiyor?

Her turda görevli masaya iki farklı malzeme koyar.
Eksik üçüncü malzemeye sahip thread'in semaforuna izin verir.

Thread'ler malzemeleri ayrı ayrı alıp diğer malzemeyi
beklemez. Böylece iki farklı thread'in birer malzeme tutup
birbirini beklemesi engellenir.

Görevli tur tamamlanmadan yeni malzeme koymaz. Çalışan thread
turu bitirip masayı boşaltınca görevliyi uyandırır.
Son turdan sonra bekleyen bütün thread'ler kapatılır.

Kontroller her turda doğru thread'in çalıştığını, olay
sırasını ve tamamlanan tur sayısının istenen sayıya
eşit olduğunu doğrular. Bu, turların üç thread arasında
eşit dağılacağını garanti etmez; seçim rastgeledir.