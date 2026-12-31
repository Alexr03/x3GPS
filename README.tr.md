<p align="center"><img src="docs/x3gps-title.png" alt="x3GPS" width="860"></p>

<p align="center">
  <a href="https://github.com/Alexr03/x3GPS/releases/latest"><img src="https://img.shields.io/github/v/release/Alexr03/x3GPS?color=008cff&label=download" alt="Son sürüm"></a>
  <img src="https://img.shields.io/github/downloads/Alexr03/x3GPS/total?color=008cff" alt="Toplam indirme">
  <img src="https://img.shields.io/badge/game%20build-1.0.2.1-008cff" alt="Oyun derlemesi 1.0.2.1">
  <img src="https://img.shields.io/badge/license-MIT-008cff" alt="MIT lisansı">
</p>

<p align="center"><a href="README.md">English</a> | <b>Türkçe</b></p>

x3GPS, haritadaki GPS'in hedef işaretinize mantıklı bir yoldan gitmesini sağlar, rota boyunca yola
oklar yerleştirir ve mini haritanın yakınlaştırmasını ayarlamanıza olanak tanır. Kendi oyun içi
menüsü olan tek bir DLL dosyasıdır: script extender gerekmez, başka bir şey kurmanız gerekmez.

<p align="center">
  <img src="docs/x3gps-menu.png" alt="Menünün Rotalar (Routes) sekmesi" width="425">
  <img src="docs/x3gps-menu-stops.png" alt="Menünün Duraklar (Stops) sekmesi" width="425">
  <img src="docs/x3gps-menu-arrows.png" alt="Menünün Oklar (Arrows) sekmesi" width="425">
  <img src="docs/x3gps-menu-style.png" alt="Menünün Görünüm (Style) sekmesi" width="425">
  <img src="docs/x3gps-menu-turns.png" alt="Menünün Dönüşler (Turns) sekmesi" width="425">
  <img src="docs/x3gps-menu-minimap.png" alt="Menünün Mini harita (Minimap) sekmesi" width="425">
</p>

## Ne yapar?

Oyunun GPS'i yalnızca kurallara uygun rotalar planlar ve işaretinize en yakın yol şeridini hedefler.
İşareti caddenin yanlış tarafına birkaç metre kaydırarak bırakırsanız, o tarafa varabilmek için sizi
bloğun etrafından dolaştırır. Oyun içinde ölçülen örnek: aynı cadde üzerinde birbirinden 12 m uzaktaki
iki işaret için 1321 m ve 2637 m uzunluğunda rotalar çıktı.

- **Ters yöne izin ver.** Rota, tek yönlü caddelerde ters yönde ilerleyebilir.
- **İşaretin daha uygun tarafına yönlendir.** İşaretinize birkaç metre uzaktaki bir noktaya çok daha
  kısa bir rotayla ulaşılabiliyorsa rota oraya gider. İşaretiniz koyduğunuz yerde kalır.
- **En hızlı değil, en kısa mesafe.** Planlamayı süreye göre değil, metreye göre yapar.
- **Birden fazla durak.** Haritaya tekrar tıklayarak durak ekleyin; rotanın sonundan önce en fazla sekiz durak.
- **Polisten kaçın.** Rotalar kırmızı aranma bölgelerinin ve polisin arama yaptığı dairenin etrafından dolaşır.
- **En yakınını bul.** Silah dükkânı, benzin istasyonu, garaj ve on altı mekân türü daha; yakınınızda ya da yol üstünde.
- **Normal kamerayla otomatik sürüş.** Oyun rotanızı sinematik görünüme geçmeden sürer.
- **Yolda rota okları.** Araç sürerken oyunun kendi yarış okları hedef işaretinize giden rota boyunca
  uzanır; böylece mini haritaya bakmadan rotayı takip edebilirsiniz. Okların rengini, aralığını, ne
  kadar ileriye uzanacağını ve yanıp sönerek mi yoksa sabit mi duracağını seçebilirsiniz. İsterseniz
  okların yerine tek bir düz çizgi seçin.
- **Dönüşlerin üzerinde havada duran oklar.** İlerideki her dönüşün üzerinde daha büyük bir ok yönü gösterir.
- **Otomatik sinyal.** Aracınız rotadaki dönüşten önce kendiliğinden sinyal verir.
- **Sesli yol tarifi.** Bir ses, üç karakterden biriyle dönüşleri söyler.
- **Mini harita yakınlaştırması.** Yaya için bir, araç sürerken bir yakınlaştırma değeri; oyunun kendi
  değerinin %30'u (uzak) ile %300'ü (yakın) arasında.
- **Mini haritanın yeri ve boyutu.** Mini haritayı ekranda istediğiniz yere taşıyın, boyutunu yarısından
  iki katına kadar ayarlayın, isterseniz kuzeyi hep yukarıda tutun.

Bir ayarı değiştirdiğinizde mevcut işaretinize giden rota, duraklatma haritasında da olmak üzere,
hemen yeniden planlanır.

## Örnekler

Her görselde aynı işaret ve aynı araç kullanılmıştır: oyunun kendi rotası kırmızı, **Shortest**
(en kısa) hazır ayarındaki x3GPS ise camgöbeği renktedir.

<p align="center"><img src="docs/x3gps-example-1.png" alt="Oyun, işarete ulaşmak için bloğun etrafından dolaştırıyor; x3GPS doğrudan gidiyor" width="720"></p>

<p align="center"><img src="docs/x3gps-example-2.png" alt="Oyun otoyoldan gidip geri dönen bir rota çiziyor; x3GPS bağlantı yolunu kullanıyor" width="720"></p>

Mini haritanın oyunun kendi yakınlaştırmasındaki ve %30'daki görünümü; %30'da üç kattan fazla uzağı
görebilirsiniz. Hızlandıkça oyun daha da uzaklaştırır.

<p align="center"><img src="docs/x3gps-minimap.png" alt="Mini harita: %100'de, dururken %30'da ve hızla sürerken %30'da" width="860"></p>

## Duraklar

Bir hedef işareti varken haritaya tıklamak rotaya bir yer ekler: son tıklanan yer rotanın sonudur,
diğerleri yol üstündeki duraklardır ve her birinin kendi renginde bir işareti olur.

| Haritada | İşlevi |
| --- | --- |
| Bir yere tıklayın | Orası rotanın yeni sonu olur; eski son durağa dönüşür |
| Fare düğmesini bir yerin üzerinde basılı tutun | Orayı yolu en az uzatacağı sıraya ekler |
| Bir durağa tıklayın | Durağı rotadan çıkarır |
| Rotanın sonuna tıklayın | Onu çıkarır; bu durumda son durak rotanın sonu olur |

Gerisi menünün **Stops** (duraklar) sekmesindedir. **Clicks add stops** (tıklamak durak eklesin)
**Off** (kapalı) veya **With T held** (T basılıyken) de olabilir; o zaman düz bir tıklama, oyundaki
gibi yeni bir rota başlatır. **Shortest order** (en kısa sıra) durakları sıralar. **Clear the route**
(rotayı temizle) her şeyi kaldırır. **Place to find** (aranacak yer) bir mekân türü seçer ve en
yakınının ne kadar uzakta olduğunu söyler; **Go to the nearest** (en yakınına git) onu sıradaki
durağınız yapar, **Add one on the way** (yol üstünden ekle) ise yolu en az uzatanı seçer. Yalnızca
oyunun haritanızda gösterdiği yerler bulunur.

- Bir durağa yaklaşık 40 m yaklaştığınızda o durak geçilmiş sayılır. Sonraki bir durağa önce
  ulaşırsanız o da tamamlanmış olur.
- Duraklardan geçen rotalar x3GPS'in kendi rotalarıdır; yolda durak ya da polis yoksa oyunun
  rotaları eskisi gibi kullanılır.
- Görevler sırasında ve rota başka bir betiğin elindeyken rotalar oyuna bırakılır.

**Avoid the police** (polisten kaçın; **Routes** sekmesi) oyunun kırmızıyla gösterdiği bölgelerin,
arandığınız ve gözden kaybolduğunuz sırada da arama dairesinin etrafından dolaşır; bu çok daha uzun
olmadıkça. Bölgeler belirip kayboldukça rota yeniden planlanır.

**Auto drive** (otomatik sürüş; **Routes** sekmesi) oyunun kendi otomatik sürüşüdür, ama normal
kamerayla. Kontrolü geri almak için direksiyonu çevirin, el frenini kullanın ya da freni basılı tutun.

## Rota okları

Araç sürerken hedef işaretinize giden rota boyunca yolun üzerine oklar yerleşir; böylece mini haritaya
bakmadan rotayı takip edebilirsiniz. Bunlar oyunun kendi yarış oklarıdır: yolun eğimini izler, aracın
birkaç metre önünden başlar, onlara ulaştıkça solar ve araç on saniye hareketsiz kaldığında kaybolur.

| Menü satırı | Seçenekler | Başlangıç değeri |
| --- | --- | --- |
| Route on the road (yolda rota) | On (açık), Off (kapalı) | On |
| Look (görünüm) | Arrows (oklar) veya Line (tek bir düz çizgi). Aralık, mesafe ve yanıp sönme yalnızca oklar içindir | Arrows |
| Colour (renk) | Route (mini haritadaki rota çizgisinin rengi), White (beyaz), Yellow (sarı), Orange (turuncu), Red (kırmızı), Pink (pembe), Purple (mor), Blue (mavi), Green (yeşil), Race pink (oyunun kendi yarış pembesi) | Blue |
| Spacing (aralık) | Bir oktan diğerine 3 - 10 m | 5 m |
| Distance (mesafe) | Önünüzde 50 - 600 m | 200 m |
| Pulse (yanıp sönme) | On: sizden uzağa doğru ilerleyen bir dalga. Off: oklar sabit durur | On |
| On mission routes (görev rotalarında) | On, Off: hedef işaretiniz yokken görevin rotası boyunca oklar | On |
| Mission colour (görev rengi) | Aynı renkler | Race pink |

**Style** (görünüm) sekmesi okları daha az ya da daha çok göze çarpar hâle getirir:

| Menü satırı | Seçenekler | Başlangıç değeri |
| --- | --- | --- |
| Arrow style (ok stili) | Subtle (sade), Normal, Bold (belirgin): aşağıdaki dört satırı birlikte ayarlar | Normal |
| Opacity (opaklık) | %10 - %100. Havada duran oklar ve çizgi de buna uyar | %100 |
| Size (boyut) | %50 - %200 | %100 |
| Far arrows fade (uzaktaki oklar solsun) | On: ok ne kadar ilerideyse o kadar soluktur | Off |
| Arrows show (oklar nerede görünsün) | All (rotanın tamamında), Fewer (düzlüklerde daha az), Near turns (yalnızca dönüşlerin yakınında) | All |

**Subtle**: %50 opaklık, %80 boyut, uzaktaki oklar soluk ve düzlüklerde daha az ok. **Bold**: %140 boyut.

- Renkler oyunun kendi renkleridir, dolayısıyla oyunun renk körlüğü ayarlarına uyar.
- Oyunun verebileceği yaklaşık 67 ok vardır; bu yüzden 5 m aralıkla, mesafe ne kadar yüksek
  ayarlanırsa ayarlansın, 320 m'ye uzanırlar. Daha uzağa ulaşmak için aralığı artırın.
- Oyuna maliyetleri düşüktür: bir ok bir kez oluşturulur ve ardından olduğu yerde durur.
  `x3gps.log`, x3GPS'in her tick'te (oyun döngüsü adımında) ne kadar süre harcadığını ve bunun ne
  kadarının oklara ait olduğunu dakikada bir yazar.

### Dönüşler

Menünün **Turns** sekmesindedir; başlangıçta hepsi açıktır:

- **Havada duran oklar** (Floating arrows) her dönüşün ortasının 5 m üzerinde, 150 m ileriye kadar
  asılı durur. Sola ya da sağa; yol ayrımında veya çıkışta soldan ya da sağdan devam etmeniz
  gerekiyorsa o yana doğru yarım yukarı bakar. Okların rengini alır ve yoldaki oklar kapalıyken de
  açık olabilir.
- **Sinyaller** dönüşten, yol ayrımından, çıkıştan ya da U dönüşünden dört saniye önce (hızınıza göre
  30 - 150 m) yanar, ışıkta beklerken yanık kalır ve dönüşü tamamlayınca söner.
- İkisi de rotanın ne kadar kıvrıldığına ve oyunun o rota için verdiği yön tariflerine bakar: hafif
  bir viraj dönüş sayılmaz, düz geçtiğiniz bir yol ayrımı da öyle. Çok keskin bir viraj dönüş sayılır.

### Sesli yol tarifi

Bir ses aynı dönüşleri, her birini bir kez söyler: 200 yarda önceden ("In two hundred yards, turn
left", yani "İki yüz yarda sonra sola dönün"), hızlı sürerken 400 yardaya kadar; birbirine yakın iki
dönüşü tek seferde. Köşeye vardığınızda bir uyarı sesi çalar. Sözler zamanında yetişemeyecek kadar
hızlıysanız daha kısasını söyler ya da işi uyarı sesine bırakır. Yola çıkarken, varışta ve birkaç
saniye yanlış yöne gittiğinizde de konuşur. Anonslar İngilizcedir.

| Ses | Nasıl konuşur? |
| --- | --- |
| **Calm** (sakin) | "In two hundred yards, turn left." Kibar bir İngiliz kadın. Başlangıçta seçili olan budur. |
| **Dry** (ciddi) | "Left in two hundred yards." İfadesiz bir İngiliz erkek. |
| **Vice** | "Two hundred yards, hang a left!" Neşeli bir Amerikalı radyo sunucusu. |

Menünün **Turns** sekmesinden birini ya da **Off** seçeneğini seçin: seçtiğinizde bir cümle söyler.
Ses düzeyi ve uyarı sesi hemen altındadır. Görev rotasında (**On mission routes** açıkken) yalnızca
dönüşleri söyler. Ses oyun üzerinden değil Windows üzerinden çalar; bu yüzden oyunun ses ayarları
onu etkilemez.

## Kurulum

1. [Releases](https://github.com/Alexr03/x3GPS/releases/latest) sayfasından zip dosyasını indirip açın.
2. `x3GPS.dll` dosyasını runner'ınızın mods klasörüne sürükleyin (klasör yoksa oluşturun):
   - Vodka 0.7.0 ve sonrası: `vodka.exe` dosyasının yanındaki `mods`.
   - larp ve 0.7.0 öncesi Vodka: `%LOCALAPPDATA%\larp\mods`.
3. Oyunu başlatın ve **Home** tuşuna basın.

AmericasLauncher bunu sizin yerinize yapabilir: **Mods**, **Browse Portwatch mods**, **x3GPS**,
**Review install**.

**Linux:** GegudeBR, PengVIn için ayrı bir port geliştiriyor:
[x3gps-pengvin](https://github.com/GegudeBR/x3gps-pengvin). Onunla ilgili sorunları lütfen orada bildirin.

Güncellemek için yeni `x3GPS.dll` dosyasını eskisinin üzerine sürükleyin; `x3gps.ini` dosyasındaki
ayarlarınız korunur. x3GPS'i kaldırmak için `x3GPS.dll` dosyasını ve yanındaki `x3gps.ini` ile
`x3gps.log` dosyalarını silin.

x3GPS, 1.0.2.1 oyun derlemesi içindir. Başka bir derlemede hiçbir şey yapmaz ve bunu `x3gps.log`
dosyasına yazar.

## Menü

> Oyun içi menü İngilizcedir; aşağıda menüdeki adlar aynen verilmiş, Türkçe karşılıkları ayraç içinde
> belirtilmiştir.

| Tuş | İşlevi |
| --- | --- |
| Home | Menüyü açar ve kapatır |
| Q, E | Sekme değiştirir: Routes (rotalar), Stops (duraklar), Arrows (oklar), Style (görünüm), Turns (dönüşler) veya Minimap (mini harita) |
| Yukarı, Aşağı ok | Satırlar arasında gezinir |
| Sol, Sağ ok, Enter | Satırı değiştirir. Satırda Enter yazıyorsa o işlemi yapar |
| Backspace, Escape | Kapatır |

Menü açıkken bu tuşlar oyuna iletilmez. Satırların altındaki yazı, seçili satırın ne yaptığını anlatır.

**Routes** sekmesinin ilk satırı, rota seçeneklerinin dört hazır ayarı arasında geçiş yapar:

| Hazır ayar | Ters yön | Daha uygun taraf | Planlama ölçütü |
| --- | --- | --- | --- |
| **Default** (varsayılan) | kapalı | kapalı | süre: oyunun kendi rotalaması, değiştirilmemiş |
| **Smart** (akıllı) | açık | açık | süre |
| **Shortest** (en kısa) | açık | açık | mesafe |
| **Legal** (kurallara uygun) | kapalı | açık | süre |

Yeni kurulumda **Smart** seçilidir.

Aynı sekmedeki **Avoid highways** (otoyollardan kaçın) hazır ayarların parçası değildir: **Off**
(kapalı), **Bicycles, scooters** (bisiklet ve scooter) veya **Always** (her zaman). İşaret ya da siz bir
otoyoldaysanız ve başka yol yoksa rota yine de otoyolu kullanır.

**Stops** sekmesi için [Duraklar](#duraklar), **Arrows** ve **Style** sekmeleri için
[Rota okları](#rota-okları), **Turns** sekmesi için [Dönüşler](#dönüşler) bölümüne bakın.

## Ayar dosyası

Menü, ayarları DLL'nin yanındaki `x3gps.ini` dosyasına kaydeder (dosyayı bir ayarı ilk
değiştirdiğinizde oluşturur; [depodaki örnekte](config/x3gps.ini) her ayar açıklamasıyla birlikte yer alır).
Dosyayı elle de düzenleyebilirsiniz; değişiklik yarım saniye içinde etkili olur.

| Ayar | Varsayılan | Anlamı |
| --- | --- | --- |
| `open_key` | 36 | Menüyü açan tuş; bir [Windows sanal tuş kodu](https://learn.microsoft.com/windows/win32/inputdev/virtual-key-codes). 36, Home tuşudur. |
| `ignore_one_way` | 1 | 1: rotaların tek yönlü caddelerde ters yönde ilerlemesine izin verir. |
| `best_side` | 1 | 1: işaretin daha uygun tarafına yönlendirir. |
| `shortest_distance` | 0 | 1: mesafeye göre, 0: süreye göre planlar. |
| `avoid_highways` | 1 | Rotaları otoyollardan uzak tutar: 0 hiçbir zaman, 1 bisiklet veya scooter kullanırken, 2 her araçta. |
| `avoid_police` | 1 | 1: kırmızı aranma bölgelerinin ve polisin arama dairesinin etrafından dolaşır. |
| `stops` | 1 | Haritaya tıklamak durak ekler: 0 kapalı, 1 her tıklamada, 2 T basılıyken. |
| `find_kind` | 0 | Aranacak mekân türü, menüdeki sırayla. |
| `minimap_zoom` | 100 | Yayayken mini harita yakınlaştırması, yüzde olarak. 200 iki kat yakın, 50 iki kat uzağı gösterir. |
| `minimap_zoom_driving` | 100 | Aynı ayarın araçtayken geçerli olanı. |
| `minimap_across` | 0 | Mini haritayı sağa taşır: 0 oyunun kendi yeri, 100 ekranın sağ kenarı. |
| `minimap_up` | 0 | Yukarı taşır: 0 oyunun kendi yeri, 100 ekranın üstü. |
| `minimap_size` | 100 | Boyutu, oyunun kendi boyutunun yüzdesi olarak, 50 - 200. |
| `minimap_north` | 0 | 1: kuzey hep yukarıda kalır; harita yerine okunuz döner. |
| `arrows` | 1 | 1: hedef işaretinize giden rota boyunca yola ok yerleştirir. |
| `arrows_look` | 0 | 0 oklar, 1 düz çizgi. |
| `arrows_colour` | 7 | 0 Route, 1 White, 2 Yellow, 3 Orange, 4 Red, 5 Pink, 6 Purple, 7 Blue, 8 Green, 9 Race pink. |
| `arrows_spacing` | 5 | Bir oktan diğerine metre cinsinden mesafe, 3 - 10. |
| `arrows_distance` | 200 | Okların ne kadar ileriye uzanacağı, 50 - 600 m. Oyunun verebileceği yaklaşık 67 ok olduğundan 5 m aralıkla 320 m'ye uzanırlar. |
| `arrows_pulse` | 1 | 1: oklar sizden uzağa doğru ilerleyen bir dalga halinde yanıp söner; 0: sabit durur. |
| `arrows_opacity` | 100 | Okların ve çizginin belirginliği, %10 - %100. |
| `arrows_size` | 100 | Yoldaki okların büyüklüğü, %50 - %200. |
| `arrows_far_fade` | 0 | 1: uzaktaki oklar daha soluk görünür. |
| `arrows_show` | 0 | 0 oklar rotanın tamamında, 1 düzlüklerde daha az, 2 yalnızca dönüşlerin yakınında. |
| `arrows_mission` | 1 | 1: hedef işaretiniz yokken görevin rotası boyunca da ok yerleştirir. |
| `arrows_mission_colour` | 9 | Oradaki renkleri, aynı numaralarla. |
| `turn_signs` | 1 | 1: ilerideki her dönüşün üzerinde daha büyük bir ok gösterir. `arrows` 0 iken de çalışır. |
| `turn_signals` | 1 | 1: rotadaki her dönüşten önce aracınızın sinyalini yakar. |
| `voice` | 1 | Sesli yol tarifi: 0 kapalı, 1 Calm, 2 Dry, 3 Vice. |
| `voice_volume` | 20 | Ses düzeyi, 0 - 100. |
| `voice_chime` | 1 | 1: dönüşe vardığınızda uyarı sesi çalar. |

## Bilmeniz gerekenler

- **Yayayken oyun rota planlamaz.** x3GPS rotaları bir araca bindiğinizde değiştirir.
- **Yalnızca siz sürerken.** Takside, RydeMe aracında ya da başka bir yolcu koltuğunda rota oyunun
  kendi rotasıdır.
- **Daha uygun tarafın aranması birkaç saniye sürer.** Önce oyunun kendi rotası görünür, daha iyisi
  bulunursa ona geçilir.
- **Bisiklet ve scooter ayrımı tahmine dayanır.** Bisiklet, oyunun bisiklet olarak adlandırdığı
  araçtır; scooter ise azami hızı 30 m/s'nin altında olan bir motosiklettir. İkisi de henüz oyunda
  denenmedi: `x3gps.log`, her aracın ne olarak algılandığını yazar.
- **Oklar yalnızca araç sürerken görünür.** Kendi hedef işaretinizin rotasını, işaretiniz yoksa
  görevin rotasını izlerler; her görev rota planlamaz, yarışlar da kendi oklarını korur. On saniye
  hareketsiz kaldığınızda solarak kaybolurlar. İlerideki yol henüz yüklenmediyse, yüklenene kadar
  rotanın biraz üzerinde dururlar.
- **Kendi koyduğunuz hedef işareti için tasarlanmıştır.** Görevlerin belirlediği rotalarla
  denenmemiştir.
- **Menü, oyun penceresinin üzerine yerleştirilen bir paneldir.** Yalnızca oyunu kaydeden bir
  görüntüde görünmez.
- **Script extender ile birlikte çalışır.** x3GPS'in buna ihtiyacı yoktur. ViceHook yüklüyse (VISE
  kendi `ViceHook.dll` dosyasıyla gelir) x3GPS tick'ini ondan alır ve oyunun native işlevlerine
  dokunmaz; böylece bunlara hook uygulayan modlara engel olmaz. `x3gps.log`, tick'lerin nereden
  geldiğini yazar.
- **[GPS-Tools](https://github.com/Broekmans/GPS-Tools) da yüklüyse** duraklardan geçen rotaları ikisinden
  yalnızca biri planlayabilir. O önce yüklendiyse x3GPS kendi duraklarını ve polisten kaçınmayı kapalı
  tutar ve bunu günlük dosyasına yazar.
- **Bir sorun mu var?** DLL'nin yanındaki `x3gps.log`, x3GPS'in her hedef işareti için ne yaptığını
  yazar; örneğin `route 1304 m instead of 2638 m, aimed 14 m from the pin` (2638 m yerine 1304 m'lik
  rota, işaretten 14 m uzağı hedefliyor).

## Kendiniz derleyin

Visual Studio'nun C++ araçlarına ve CMake'e ihtiyacınız var.

```
cmake -S . -B build -A x64
cmake --build build --config Release
```

DLL dosyası `build\Release\x3GPS.dll` konumunda oluşur. x3GPS'in nasıl çalıştığı ve oyunun GPS'i
hakkında bilinenler [docs/gps-notes.md](docs/gps-notes.md) belgesinde (İngilizce) anlatılır.

## Sürüm yayımlama

`CMakeLists.txt` dosyasında sürümü belirleyin, [CHANGELOG.md](CHANGELOG.md) dosyasına bu sürümün
bölümünü ekleyin, ardından `release/<version>` adlı bir dal gönderin (push). İş akışı DLL'yi derler ve
`x3GPS-v<version>.zip` dosyasını, sürüm notları olarak o bölümle birlikte `v<version>` sürümü olarak
yayımlar.

## Lisans

MIT; bkz. [LICENSE](LICENSE). Oyunun yol oklarının nasıl çalıştığı (simge yuvaları ve işlevleri, ok
renklerinin adları, rota noktalarının yeri), SpysyWeeb tarafından geliştirilen ve yine MIT lisanslı
olan [Route Arrows](https://github.com/SpysyWeeb/route-arrows) projesinden; oyunun bir rotanın yön
tariflerini nerede tuttuğu ise garuspl tarafından geliştirilen
[GPS HUD](https://github.com/garuspl/gta6-gps-hud) projesinden öğrenilmiştir. Buradaki ok kodu x3GPS'e
özgüdür.

Duraklar, polisten kaçınma, mekân bulucu, normal kamerayla otomatik sürüş ve düz çizgi, Broekmans'ın
[GPS-Tools](https://github.com/Broekmans/GPS-Tools) projesi (MIT,
[lisansı](vendor/gps-tools/LICENSE)) üzerine kuruludur: rota araması olduğu gibi kullanılmış, gerisi
ondan uyarlanmıştır. Sesler [scripts/make-voices.py](scripts/make-voices.py) ile
[Kokoro](https://huggingface.co/hexgrad/Kokoro-82M) (Apache 2.0) kullanılarak üretilmiştir. Yukarıdaki
başlık, her ikisi de SIL Open Font License kapsamında olan Chakra Petch ve Barlow yazı tipleriyle
hazırlanmıştır.
