# B1: Paylaşılan sayaç deneyi

Tarih: 11 Aralık 2026
Ortam: macOS
Thread sayısı: 4
Her thread için artırma sayısı: 100000
Beklenen toplam: 400000

| Mod | Deneme | Beklenen | Gerçek | Süre (saniye) |
|---|---|---|---|---|
| safe | 1 | 400000 | 400000 | 0.006189 |
| safe | 2 | 400000 | 400000 | 0.005741 |
| safe | 3 | 400000 | 400000 | 0.006022 |
| safe | 4 | 400000 | 400000 | 0.005352 |
| safe | 5 | 400000 | 400000 | 0.006135 |
| unsafe | 1 | 400000 | 106959 | 0.000313 |
| unsafe | 2 | 400000 | 182977 | 0.000847 |
| unsafe | 3 | 400000 | 106504 | 0.000314 |
| unsafe | 4 | 400000 | 115402 | 0.000324 |
| unsafe | 5 | 400000 | 107435 | 0.000311 |

## Açıklama

Sayacı artırma işlemi okuma, artırma ve yazma adımlarından oluşur
(load–add–store). İki thread aynı değeri okuyup artırılmış aynı değeri
yazabilir. Böylece iki artış yerine yalnızca bir artış kaydedilir.

Unsafe modunda eşzamanlı erişim korunmadığından veri yarışı vardır.
Bu denemelerde güncellemeler kaybolmuş ve sonuç beklenenden düşük çıkmıştır.
Başka çalıştırmalarda farklı sonuçlar oluşabilir.

Safe modunda mutex bu işlemi aynı anda yalnızca bir thread'in yapmasını
sağlar. Beş denemenin tamamında beklenen toplam elde edilmiştir.

Bu ölçümlerde safe modu daha uzun sürmüştür. Mutex kullanımı ve
thread'lerin kilidi beklemesi ek süre oluşturur.
Süreler bu çalıştırma ortamına aittir.