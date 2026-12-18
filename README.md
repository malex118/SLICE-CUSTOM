# Slice Outline (FFGL untuk Resolume)

Effect yang menggambar outline slice 4 sudut di atas video. Tiap sudut punya
parameter X/Y sendiri, jadi bentuknya bisa jajar genjang, trapesium, atau
quad bebas.

## Cara build
1. Buat repo GitHub baru, upload isi folder ini (folder `plugin` dan `.github`).
2. Buka tab **Actions**, tunggu workflow "Build SliceOutline FFGL" selesai (hijau).
3. Download artifact `SliceOutline-dll`, taruh `SliceOutline.dll` di folder
   Extra Effects Resolume (Preferences > Video > Extra Effects Folder), restart Resolume.

## Parameter
- TL / TR / BR / BL X dan Y: posisi tiap sudut (0 = kiri/bawah, 1 = kanan/atas)
- Thickness, Softness: tebal dan kehalusan garis
- Red / Green / Blue, Line Opacity: warna dan opacity garis
- Fill Opacity: isi slice dengan warna yang sama
- Corner Dots: titik di tiap sudut (titik TL berwarna putih sebagai penanda urutan)
- Dot Size, Dashed, Show Input (matikan untuk outline di atas hitam transparan)
- Show Edges: matikan kalau mau ornamen sudut saja tanpa garis sisi
- Corner Style: Off, L Bracket, Double L, Stepped, Square Key, Custom Image
- Corner Size, Corner Line Width: ukuran dan tebal ornamen sudut
- Corner Image + Invert Image: ornamen sendiri dari file gambar (lihat bawah)

## Ornamen sudut
Ornamen otomatis dipasang di keempat sudut dan mengikuti sudut slice
(kalau sudutnya miring, ornamennya ikut miring/menyesuaikan).

Untuk ornamen seperti motif ukiran/floral, pakai Corner Style = Custom Image
lalu pilih file di Corner Image:
- Gambar harus satu ornamen untuk sudut KIRI-ATAS (lengan ke kanan dan ke bawah),
  satu ornamen per file. Plugin memutar otomatis untuk 3 sudut lainnya.
- PNG transparan: bentuk diambil dari alpha. Gambar hitam di latar putih: diambil
  dari gelap-terangnya. Kalau terbalik (putih di latar hitam), nyalakan Invert Image.
- Format: png, jpg, bmp, tga. Hindari nama folder/file dengan huruf non-ASCII.
- Pakai gambar milik sendiri atau yang lisensinya sudah dibeli (bukan preview
  berwatermark).

## Banyak slice
Pasang effect ini sekali per slice (misal 6 slice = 6 instance di layer/composition).
Tiap instance punya 8 sudut sendiri. Simpan sebagai preset effect supaya cepat.
