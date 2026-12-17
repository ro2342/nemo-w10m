// Nemo's interface text in the phone's language.
//
// The Portuguese text in the code is the key; Tr() returns it translated into the
// phone's first language (GlobalizationPreferences), or English when the phone's
// language is not one of these. Add a language: one more column in every row and
// one more case in Lang().
#pragma once

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.System.UserProfile.h>

#include <array>
#include <string>
#include <string_view>
#include <unordered_map>

namespace gecko_w10m::client {

// Column order in the table below.
enum class UiLang { Pt = -1, En = 0, Es, Ru, Id, De, Tr };

inline UiLang Lang() {
  static const UiLang lang = [] {
    std::wstring tag;
    try {
      auto langs = winrt::Windows::System::UserProfile::GlobalizationPreferences::Languages();
      if (langs.Size() > 0) tag = std::wstring(langs.GetAt(0));
    } catch (...) {
    }
    std::wstring base = tag.substr(0, tag.find(L'-'));
    for (auto& c : base) c = (wchar_t)towlower(c);
    if (base == L"pt") return UiLang::Pt;
    if (base == L"es") return UiLang::Es;
    if (base == L"ru") return UiLang::Ru;
    if (base == L"id" || base == L"in") return UiLang::Id;
    if (base == L"de") return UiLang::De;
    if (base == L"tr") return UiLang::Tr;
    return UiLang::En;
  }();
  return lang;
}

// Short code for the chrome side (nemo-ui.js toasts).
inline const wchar_t* LangCode() {
  switch (Lang()) {
    case UiLang::Pt: return L"pt";
    case UiLang::Es: return L"es";
    case UiLang::Ru: return L"ru";
    case UiLang::Id: return L"id";
    case UiLang::De: return L"de";
    case UiLang::Tr: return L"tr";
    default: return L"en";
  }
}

//                                  en, es, ru, id, de, tr
using Row = std::array<const wchar_t*, 6>;

inline const std::unordered_map<std::wstring_view, Row>& Strings() {
  static const std::unordered_map<std::wstring_view, Row> t = {
    // toolbar / editor
    {L"Pesquisar ou digitar endereço", {L"Search or enter address", L"Buscar o escribir dirección", L"Поиск или адрес", L"Cari atau ketik alamat", L"Suchen oder Adresse eingeben", L"Ara veya adres gir"}},
    {L"Ativado", {L"On", L"Activado", L"Вкл.", L"Aktif", L"An", L"Açık"}},
    {L"Desativado", {L"Off", L"Desactivado", L"Выкл.", L"Nonaktif", L"Aus", L"Kapalı"}},
    // menu
    {L"Nova aba", {L"New tab", L"Nueva pestaña", L"Новая вкладка", L"Tab baru", L"Neuer Tab", L"Yeni sekme"}},
    {L"Favoritos", {L"Bookmarks", L"Marcadores", L"Закладки", L"Markah", L"Lesezeichen", L"Yer imleri"}},
    {L"Histórico", {L"History", L"Historial", L"История", L"Riwayat", L"Chronik", L"Geçmiş"}},
    {L"Downloads", {L"Downloads", L"Descargas", L"Загрузки", L"Unduhan", L"Downloads", L"İndirilenler"}},
    {L"Extensões", {L"Extensions", L"Extensiones", L"Расширения", L"Ekstensi", L"Erweiterungen", L"Uzantılar"}},
    {L"Localizar na página", {L"Find in page", L"Buscar en la página", L"Найти на странице", L"Cari di halaman", L"Auf Seite suchen", L"Sayfada bul"}},
    {L"Site para computador", {L"Desktop site", L"Sitio de escritorio", L"Версия для ПК", L"Situs desktop", L"Desktop-Version", L"Masaüstü sitesi"}},
    {L"Configurações", {L"Settings", L"Ajustes", L"Настройки", L"Pengaturan", L"Einstellungen", L"Ayarlar"}},
    // tabs / lists / home
    {L"Abas abertas (", {L"Open tabs (", L"Pestañas abiertas (", L"Открытые вкладки (", L"Tab terbuka (", L"Offene Tabs (", L"Açık sekmeler ("}},
    {L"   Carregando...", {L"   Loading...", L"   Cargando...", L"   Загрузка...", L"   Memuat...", L"   Wird geladen...", L"   Yükleniyor..."}},
    {L"Carregando...", {L"Loading...", L"Cargando...", L"Загрузка...", L"Memuat...", L"Wird geladen...", L"Yükleniyor..."}},
    {L"Nada por aqui ainda.", {L"Nothing here yet.", L"Aún no hay nada.", L"Здесь пока пусто.", L"Belum ada apa-apa.", L"Hier ist noch nichts.", L"Burada henüz bir şey yok."}},
    {L"Visitados recentemente", {L"Recently visited", L"Visitados recientemente", L"Недавно посещённые", L"Baru dikunjungi", L"Zuletzt besucht", L"Son ziyaret edilenler"}},
    // settings
    {L"Claro", {L"Light", L"Claro", L"Светлая", L"Terang", L"Hell", L"Açık"}},
    {L"Escuro", {L"Dark", L"Oscuro", L"Тёмная", L"Gelap", L"Dunkel", L"Koyu"}},
    {L"Seguir o celular", {L"Follow phone", L"Igual que el teléfono", L"Как в системе", L"Ikuti ponsel", L"Wie das Telefon", L"Telefonu izle"}},
    {L"Mecanismo de pesquisa", {L"Search engine", L"Buscador", L"Поисковая система", L"Mesin pencari", L"Suchmaschine", L"Arama motoru"}},
    {L"Nenhum mecanismo disponível", {L"No search engine available", L"Ningún buscador disponible", L"Нет доступных поисковых систем", L"Tidak ada mesin pencari", L"Keine Suchmaschine verfügbar", L"Kullanılabilir arama motoru yok"}},
    {L"Tema", {L"Theme", L"Tema", L"Тема", L"Tema", L"Design", L"Tema"}},
    {L"Tamanho do texto", {L"Text size", L"Tamaño del texto", L"Размер текста", L"Ukuran teks", L"Textgröße", L"Metin boyutu"}},
    {L"Proteção contra rastreamento", {L"Tracking protection", L"Protección contra rastreo", L"Защита от отслеживания", L"Perlindungan pelacakan", L"Schutz vor Aktivitätenverfolgung", L"İzleme koruması"}},
    {L"Padrão", {L"Standard", L"Estándar", L"Стандартная", L"Standar", L"Standard", L"Standart"}},
    {L"Rigorosa", {L"Strict", L"Estricta", L"Строгая", L"Ketat", L"Streng", L"Sıkı"}},
    {L"Apagar dados de navegação", {L"Delete browsing data", L"Eliminar datos de navegación", L"Удалить данные браузера", L"Hapus data penjelajahan", L"Browserdaten löschen", L"Gezinti verilerini sil"}},
    {L"Histórico de navegação e downloads", {L"Browsing and download history", L"Historial de navegación y descargas", L"История посещений и загрузок", L"Riwayat penjelajahan dan unduhan", L"Browser- und Download-Chronik", L"Gezinti ve indirme geçmişi"}},
    {L"Cookies e dados de sites", {L"Cookies and site data", L"Cookies y datos de sitios", L"Куки и данные сайтов", L"Kuki dan data situs", L"Cookies und Website-Daten", L"Çerezler ve site verileri"}},
    {L"Imagens e arquivos em cache", {L"Cached images and files", L"Imágenes y archivos en caché", L"Кэшированные изображения и файлы", L"Gambar dan file dalam cache", L"Zwischengespeicherte Bilder und Dateien", L"Önbellekteki resimler ve dosyalar"}},
    {L"Apagar dados", {L"Delete data", L"Eliminar datos", L"Удалить данные", L"Hapus data", L"Daten löschen", L"Verileri sil"}},
    {L"Geral", {L"General", L"General", L"Общие", L"Umum", L"Allgemein", L"Genel"}},
    {L"Privacidade e segurança", {L"Privacy and security", L"Privacidad y seguridad", L"Приватность и защита", L"Privasi dan keamanan", L"Datenschutz und Sicherheit", L"Gizlilik ve güvenlik"}},
    {L"Sempre usar navegação privada", {L"Always use private browsing", L"Usar siempre navegación privada", L"Всегда приватный режим", L"Selalu gunakan penjelajahan pribadi", L"Immer privaten Modus verwenden", L"Her zaman gizli gezinti kullan"}},
    {L"Perguntar onde salvar cada arquivo", {L"Ask where to save each file", L"Preguntar dónde guardar cada archivo", L"Спрашивать, куда сохранять", L"Tanya lokasi simpan tiap file", L"Bei jeder Datei fragen, wo sie gespeichert wird", L"Her dosyanın nereye kaydedileceğini sor"}},
    {L"Você escolhe a pasta e o nome", {L"You pick the folder and the name", L"Eliges la carpeta y el nombre", L"Вы выбираете папку и имя", L"Anda memilih folder dan nama", L"Du wählst Ordner und Namen", L"Klasörü ve adı sen seçersin"}},
    {L"Vai direto para Downloads\\Nemo", {L"Goes straight to Downloads\\Nemo", L"Va directo a Downloads\\Nemo", L"Сразу в Downloads\\Nemo", L"Langsung ke Downloads\\Nemo", L"Direkt nach Downloads\\Nemo", L"Doğrudan Downloads\\Nemo klasörüne gider"}},
    {L"Vale depois de reabrir o app", {L"Applies after reopening the app", L"Se aplica al volver a abrir la app", L"Сработает после перезапуска", L"Berlaku setelah aplikasi dibuka ulang", L"Gilt nach Neustart der App", L"Uygulama yeniden açılınca geçerli olur"}},
    {L"Avançado", {L"Advanced", L"Avanzado", L"Дополнительно", L"Lanjutan", L"Erweitert", L"Gelişmiş"}},
    {L"Configurações completas do motor", {L"Full engine settings", L"Ajustes completos del motor", L"Все настройки движка", L"Pengaturan lengkap mesin", L"Alle Engine-Einstellungen", L"Tüm motor ayarları"}},
    {L"Sobre", {L"About", L"Acerca de", L"О программе", L"Tentang", L"Über", L"Hakkında"}},
    {L"Motor Gecko ", {L"Gecko engine ", L"Motor Gecko ", L"Движок Gecko ", L"Mesin Gecko ", L"Gecko-Engine ", L"Gecko motoru "}},
    {L" · idioma ", {L" · language ", L" · idioma ", L" · язык ", L" · bahasa ", L" · Sprache ", L" · dil "}},
    // extensions
    {L"Procurar extensões", {L"Search extensions", L"Buscar extensiones", L"Поиск расширений", L"Cari ekstensi", L"Erweiterungen suchen", L"Uzantı ara"}},
    {L"Acessar seus dados em todos os sites", {L"Access your data for all websites", L"Acceder a tus datos en todos los sitios", L"Доступ к вашим данным на всех сайтах", L"Mengakses data Anda di semua situs", L"Auf Ihre Daten für alle Websites zugreifen", L"Tüm sitelerdeki verilerinize erişme"}},
    {L"Acessar as abas do navegador", {L"Access browser tabs", L"Acceder a las pestañas", L"Доступ к вкладкам браузера", L"Mengakses tab peramban", L"Auf Browsertabs zugreifen", L"Tarayıcı sekmelerine erişme"}},
    {L"Acessar o histórico de navegação", {L"Access browsing history", L"Acceder al historial de navegación", L"Доступ к истории посещений", L"Mengakses riwayat penjelajahan", L"Auf die Browserchronik zugreifen", L"Gezinti geçmişine erişme"}},
    {L"Ler e alterar favoritos", {L"Read and modify bookmarks", L"Leer y modificar marcadores", L"Чтение и изменение закладок", L"Membaca dan mengubah markah", L"Lesezeichen lesen und ändern", L"Yer imlerini okuma ve değiştirme"}},
    {L"Baixar arquivos e ler o histórico de downloads", {L"Download files and read download history", L"Descargar archivos y leer el historial de descargas", L"Загрузка файлов и чтение истории загрузок", L"Mengunduh file dan membaca riwayat unduhan", L"Dateien herunterladen und Download-Chronik lesen", L"Dosya indirme ve indirme geçmişini okuma"}},
    {L"Colocar dados na área de transferência", {L"Input data to the clipboard", L"Copiar datos al portapapeles", L"Запись в буфер обмена", L"Menyalin data ke papan klip", L"Daten in die Zwischenablage kopieren", L"Panoya veri yazma"}},
    {L"Ler dados da área de transferência", {L"Get data from the clipboard", L"Leer datos del portapapeles", L"Чтение буфера обмена", L"Membaca data dari papan klip", L"Daten aus der Zwischenablage lesen", L"Panodaki verileri okuma"}},
    {L"Mostrar notificações", {L"Display notifications", L"Mostrar notificaciones", L"Показ уведомлений", L"Menampilkan notifikasi", L"Benachrichtigungen anzeigen", L"Bildirim gösterme"}},
    {L"Ler e alterar configurações de privacidade", {L"Read and modify privacy settings", L"Leer y modificar ajustes de privacidad", L"Чтение и изменение настроек приватности", L"Membaca dan mengubah pengaturan privasi", L"Datenschutzeinstellungen lesen und ändern", L"Gizlilik ayarlarını okuma ve değiştirme"}},
    {L"Acessar a atividade do navegador ao navegar", {L"Access browser activity during navigation", L"Acceder a la actividad al navegar", L"Доступ к активности браузера при навигации", L"Mengakses aktivitas peramban saat menjelajah", L"Auf Browseraktivität während der Navigation zugreifen", L"Gezinirken tarayıcı etkinliğine erişme"}},
    {L"Acessar sua localização", {L"Access your location", L"Acceder a tu ubicación", L"Доступ к местоположению", L"Mengakses lokasi Anda", L"Auf Ihren Standort zugreifen", L"Konumunuza erişme"}},
    {L"Acessar seus dados em ", {L"Access your data for ", L"Acceder a tus datos en ", L"Доступ к вашим данным на ", L"Mengakses data Anda di ", L"Auf Ihre Daten zugreifen für ", L"Şu sitedeki verilerinize erişme: "}},
    {L"Instaladas", {L"Installed", L"Instaladas", L"Установленные", L"Terpasang", L"Installiert", L"Yüklü"}},
    {L"Ativada", {L"On", L"Activada", L"Включено", L"Aktif", L"Aktiviert", L"Açık"}},
    {L"Desativada", {L"Off", L"Desactivada", L"Выключено", L"Nonaktif", L"Deaktiviert", L"Kapalı"}},
    {L"Remover", {L"Remove", L"Eliminar", L"Удалить", L"Hapus", L"Entfernen", L"Kaldır"}},
    {L"Opções", {L"Options", L"Opciones", L"Параметры", L"Opsi", L"Einstellungen", L"Seçenekler"}},
    {L"Abrir", {L"Open", L"Abrir", L"Открыть", L"Buka", L"Öffnen", L"Aç"}},
    {L"Fixar na tela Início", {L"Pin to Start", L"Anclar a Inicio", L"Закрепить на начальном экране", L"Sematkan ke Mulai", L"An \"Start\" anheften", L"Başlangıç ekranına sabitle"}},
    {L"Não deu para fixar esta página", {L"Couldn't pin this page", L"No se pudo anclar esta página", L"Не удалось закрепить страницу", L"Gagal menyematkan halaman ini", L"Seite konnte nicht angeheftet werden", L"Bu sayfa sabitlenemedi"}},
    {L"O que fazer com esta extensão?", {L"What do you want to do with this extension?", L"¿Qué hacer con esta extensión?", L"Что сделать с этим расширением?", L"Apa yang ingin dilakukan dengan ekstensi ini?", L"Was soll mit dieser Erweiterung passieren?", L"Bu uzantıyla ne yapılsın?"}},
    {L"Resultados", {L"Results", L"Resultados", L"Результаты", L"Hasil", L"Ergebnisse", L"Sonuçlar"}},
    {L"Recomendadas", {L"Recommended", L"Recomendadas", L"Рекомендуемые", L"Direkomendasikan", L"Empfohlen", L"Önerilenler"}},
    {L"Não deu pra falar com o site de extensões: ", {L"Couldn't reach the add-ons site: ", L"No se pudo conectar con el sitio de extensiones: ", L"Не удалось связаться с сайтом расширений: ", L"Tidak dapat menghubungi situs ekstensi: ", L"Add-ons-Website nicht erreichbar: ", L"Uzantı sitesine ulaşılamadı: "}},
    {L"Nada encontrado. Tente outro nome.", {L"Nothing found. Try another name.", L"No se encontró nada. Prueba otro nombre.", L"Ничего не найдено. Попробуйте другое название.", L"Tidak ditemukan. Coba nama lain.", L"Nichts gefunden. Versuchen Sie einen anderen Namen.", L"Hiçbir şey bulunamadı. Başka bir ad deneyin."}},
    {L" mil usuários", {L"K users", L" mil usuarios", L" тыс. пользователей", L" rb pengguna", L" Tsd. Nutzer", L" bin kullanıcı"}},
    {L" usuários", {L" users", L" usuarios", L" пользователей", L" pengguna", L" Nutzer", L" kullanıcı"}},
    {L"Instalada", {L"Installed", L"Instalada", L"Установлено", L"Terpasang", L"Installiert", L"Yüklü"}},
    {L"Buscando detalhes...", {L"Getting details...", L"Obteniendo detalles...", L"Получение сведений...", L"Mengambil detail...", L"Details werden geladen...", L"Ayrıntılar alınıyor..."}},
    {L"Essa extensão não tem versão compatível.", {L"This extension has no compatible version.", L"Esta extensión no tiene una versión compatible.", L"У этого расширения нет совместимой версии.", L"Ekstensi ini tidak memiliki versi yang kompatibel.", L"Diese Erweiterung hat keine kompatible Version.", L"Bu uzantının uyumlu bir sürümü yok."}},
    {L"Ela não pede permissões especiais.", {L"It doesn't ask for special permissions.", L"No pide permisos especiales.", L"Особых разрешений не требуется.", L"Tidak meminta izin khusus.", L"Sie benötigt keine besonderen Berechtigungen.", L"Özel izin istemiyor."}},
    {L"Ela vai poder:", {L"It will be able to:", L"Podrá:", L"Расширение сможет:", L"Ekstensi ini akan dapat:", L"Sie wird Folgendes können:", L"Şunları yapabilecek:"}},
    {L"Adicionar ", {L"Add ", L"¿Añadir ", L"Добавить ", L"Tambahkan ", L"Hinzufügen: ", L"Ekle: "}},
    {L"Cancelar", {L"Cancel", L"Cancelar", L"Отмена", L"Batal", L"Abbrechen", L"İptal"}},
    {L"Adicionar", {L"Add", L"Añadir", L"Добавить", L"Tambahkan", L"Hinzufügen", L"Ekle"}},
  };
  return t;
}

inline const wchar_t* Tr(const wchar_t* pt) {
  const UiLang lang = Lang();
  if (lang == UiLang::Pt) return pt;
  auto const& t = Strings();
  auto it = t.find(std::wstring_view(pt));
  if (it == t.end()) return pt;
  return it->second[static_cast<int>(lang)];
}

}  // namespace gecko_w10m::client
