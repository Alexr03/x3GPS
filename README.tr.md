<p align="center"><img src="docs/x3gps-title.png" alt="x3GPS" width="860"></p>

<p align="center">
  <a href="https://github.com/Alexr03/x3GPS/releases/latest"><img src="https://img.shields.io/github/v/release/Alexr03/x3GPS?color=008cff&label=download" alt="Son sürüm"></a>
  <img src="https://img.shields.io/badge/game%20build-1.0.2.1-008cff" alt="Oyun derlemesi 1.0.2.1">
  <img src="https://img.shields.io/badge/license-MIT-008cff" alt="MIT lisansı">
</p>

<p align="center"><a href="README.md">English</a> | <b>Türkçe</b></p>

x3GPS, haritadaki GPS'in hedef işaretinize mantıklı bir yoldan gitmesini sağlar, rota boyunca yola
oklar yerleştirir ve mini haritanın yakınlaştırmasını ayarlamanıza olanak tanır. Kendi oyun içi
menüsü olan tek bir DLL dosyasıdır: script extender gerekmez, başka bir şey kurmanız gerekmez.

<p align="center"><img src="docs/x3gps-menu.png" alt="x3GPS menüsü" width="460"></p>

## Ne yapar?

Oyunun GPS'i yalnızca kurallara uygun rotalar planlar ve işaretinize en yakın yol şeridini hedefler.
İşareti caddenin yanlış tarafına birkaç metre kaydırarak bırakırsanız, o tarafa varabilmek için sizi
bloğun etrafından dolaştırır. Oyun içinde ölçülen örnek: aynı cadde üzerinde birbirinden 12 m uzaktaki
iki işaret için 1321 m ve 2637 m uzunluğunda rotalar çıktı.

- **Ters yöne izin ver.** Rota, tek yönlü caddelerde ters yönde ilerleyebilir.
- **İşaretin daha uygun tarafına yönlendir.** İşaretinize birkaç metre uzaktaki bir noktaya çok daha
  kısa bir rotayla ulaşılabiliyorsa rota oraya gider. İşaretiniz koyduğunuz yerde kalır.
- **En hızlı değil, en kısa mesafe.** Planlamayı süreye göre değil, metreye göre yapar.
- **Yolda rota okları.** Araç sürerken oyunun kendi yarış okları hedef işaretinize giden rota boyunca
  uzanır; böylece mini haritaya bakmadan rotayı takip edebilirsiniz. Okların rengini, aralığını, ne
  kadar ileriye uzanacağını ve yanıp sönerek mi yoksa sabit mi duracağını seçebilirsiniz.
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

## Rota okları

Araç sürerken hedef işaretinize giden rota boyunca yolun üzerine oklar yerleşir; böylece mini haritaya
bakmadan rotayı takip edebilirsiniz. Bunlar oyunun kendi yarış oklarıdır: yolun eğimini izler, aracın
birkaç metre önünden başlar, onlara ulaştıkça solar ve araç on saniye hareketsiz kaldığında kaybolur.

| Menü satırı | Seçenekler | Başlangıç değeri |
| --- | --- | --- |
| Route arrows on the road (yolda rota okları) | On (açık), Off (kapalı) | On |
| Arrow colour (ok rengi) | Route (mini haritadaki rota çizgisinin rengi), White (beyaz), Yellow (sarı), Orange (turuncu), Red (kırmızı), Pink (pembe), Purple (mor), Blue (mavi), Green (yeşil), Race pink (oyunun kendi yarış pembesi) | Blue |
| Arrow spacing (ok aralığı) | Bir oktan diğerine 3 - 10 m | 5 m |
| Arrow distance (ok mesafesi) | Önünüzde 50 - 600 m | 200 m |
| Arrows pulse (oklar yanıp sönsün) | On: sizden uzağa doğru ilerleyen bir dalga. Off: oklar sabit durur | On |

- Renkler oyunun kendi renkleridir, dolayısıyla oyunun renk körlüğü ayarlarına uyar.
- Oyunun verebileceği yaklaşık 67 ok vardır; bu yüzden 5 m aralıkla, mesafe ne kadar yüksek
  ayarlanırsa ayarlansın, 320 m'ye uzanırlar. Daha uzağa ulaşmak için aralığı artırın.
- Oyuna maliyetleri düşüktür: bir ok bir kez oluşturulur ve ardından olduğu yerde durur.
  `x3gps.log`, x3GPS'in her tick'te (oyun döngüsü adımında) ne kadar süre harcadığını ve bunun ne
  kadarının oklara ait olduğunu dakikada bir yazar.

## Kurulum

1. [Releases](https://github.com/Alexr03/x3GPS/releases/latest) sayfasından zip dosyasını indirip açın.
2. `x3GPS.dll` dosyasını runner'ınızın mods klasörüne sürükleyin (klasör yoksa oluşturun):
   - Vodka 0.7.0 ve sonrası: `vodka.exe` dosyasının yanındaki `mods`.
   - larp ve 0.7.0 öncesi Vodka: `%LOCALAPPDATA%\larp\mods`.
3. Oyunu başlatın ve **Home** tuşuna basın.

AmericasLauncher bunu sizin yerinize yapabilir: **Mods**, **Browse Portwatch mods**, **x3GPS**,
**Review install**.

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
| Yukarı, Aşağı ok | Satırlar arasında gezinir |
| Sol, Sağ ok, Enter | Satırı değiştirir |
| Backspace, Escape | Kapatır |

Menü açıkken bu tuşlar oyuna iletilmez.

İlk satır (**Preset**), rota seçeneklerinin dört hazır ayarı arasında geçiş yapar:

| Hazır ayar | Ters yön | Daha uygun taraf | Planlama ölçütü |
| --- | --- | --- | --- |
| **Default** (varsayılan) | kapalı | kapalı | süre: oyunun kendi rotalaması, değiştirilmemiş |
| **Smart** (akıllı) | açık | açık | süre |
| **Shortest** (en kısa) | açık | açık | mesafe |
| **Legal** (kurallara uygun) | kapalı | açık | süre |

Yeni kurulumda **Smart** seçilidir.

**Avoid highways** (otoyollardan kaçın) ayrı bir satırdır: **Off** (kapalı), **Bicycles, scooters**
(bisiklet ve scooter) veya **Always** (her zaman). İşaret ya da siz bir otoyoldaysanız ve başka yol
yoksa rota yine de otoyolu kullanır.

**Rota oklarının** beş satırı vardır: açık veya kapalı, renk, aralık, mesafe ve yanıp sönme. Her
birinin ne yaptığı için [Rota okları](#rota-okları) bölümüne bakın.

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
| `minimap_zoom` | 100 | Yayayken mini harita yakınlaştırması, yüzde olarak. 200 iki kat yakın, 50 iki kat uzağı gösterir. |
| `minimap_zoom_driving` | 100 | Aynı ayarın araçtayken geçerli olanı. |
| `minimap_across` | 0 | Mini haritayı sağa taşır: 0 oyunun kendi yeri, 100 ekranın sağ kenarı. |
| `minimap_up` | 0 | Yukarı taşır: 0 oyunun kendi yeri, 100 ekranın üstü. |
| `minimap_size` | 100 | Boyutu, oyunun kendi boyutunun yüzdesi olarak, 50 - 200. |
| `minimap_north` | 0 | 1: kuzey hep yukarıda kalır; harita yerine okunuz döner. |
| `arrows` | 1 | 1: hedef işaretinize giden rota boyunca yola ok yerleştirir. |
| `arrows_colour` | 7 | 0 Route, 1 White, 2 Yellow, 3 Orange, 4 Red, 5 Pink, 6 Purple, 7 Blue, 8 Green, 9 Race pink. |
| `arrows_spacing` | 5 | Bir oktan diğerine metre cinsinden mesafe, 3 - 10. |
| `arrows_distance` | 200 | Okların ne kadar ileriye uzanacağı, 50 - 600 m. Oyunun verebileceği yaklaşık 67 ok olduğundan 5 m aralıkla 320 m'ye uzanırlar. |
| `arrows_pulse` | 1 | 1: oklar sizden uzağa doğru ilerleyen bir dalga halinde yanıp söner; 0: sabit durur. |

## Bilmeniz gerekenler

- **Yayayken oyun rota planlamaz.** x3GPS rotaları bir araca bindiğinizde değiştirir.
- **Daha uygun tarafın aranması birkaç saniye sürer.** Önce oyunun kendi rotası görünür, daha iyisi
  bulunursa ona geçilir.
- **Bisiklet ve scooter ayrımı tahmine dayanır.** Bisiklet, oyunun bisiklet olarak adlandırdığı
  araçtır; scooter ise azami hızı 30 m/s'nin altında olan bir motosiklettir. İkisi de henüz oyunda
  denenmedi: `x3gps.log`, her aracın ne olarak algılandığını yazar.
- **Oklar yalnızca araçtayken ve kendi hedef işaretinizin rotası için görünür.** On saniye hareketsiz
  kaldığınızda solarak kaybolur. İlerideki yol henüz yüklenmediyse, yüklenene kadar rotanın biraz
  üzerinde dururlar.
- **Kendi koyduğunuz hedef işareti için tasarlanmıştır.** Görevlerin belirlediği rotalarla
  denenmemiştir.
- **Menü, oyun penceresinin üzerine yerleştirilen bir paneldir.** Yalnızca oyunu kaydeden bir
  görüntüde görünmez.
- **Script extender ile birlikte çalışır.** x3GPS'in buna ihtiyacı yoktur. ViceHook yüklüyse (VISE
  kendi `ViceHook.dll` dosyasıyla gelir) x3GPS tick'ini ondan alır ve oyunun native işlevlerine
  dokunmaz; böylece bunlara hook uygulayan modlara engel olmaz. `x3gps.log`, tick'lerin nereden
  geldiğini yazar.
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
olan [Route Arrows](https://github.com/SpysyWeeb/route-arrows) projesinden öğrenilmiştir; buradaki ok
kodu ise x3GPS'e özgüdür. Yukarıdaki başlık, her ikisi de SIL Open Font License kapsamında olan Chakra
Petch ve Barlow yazı tipleriyle hazırlanmıştır.
