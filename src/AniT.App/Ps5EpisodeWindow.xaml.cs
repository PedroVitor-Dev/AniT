using System.Globalization;
using System.Net;
using System.Net.Http;
using System.Net.Http.Headers;
using System.Windows;
using AniT.Core;
using AniT.Infrastructure;
using Microsoft.EntityFrameworkCore;

namespace AniT.App;

public partial class Ps5EpisodeWindow : Window
{
    private const long MaxBytes = 2L * 1024 * 1024 * 1024;
    private const long MaxPosition = 604800000;
    private static readonly HttpClient Client = new(new SocketsHttpHandler
    {
        AllowAutoRedirect = false,
        UseProxy = false,
        ConnectTimeout = TimeSpan.FromSeconds(4)
    }) { Timeout = TimeSpan.FromMinutes(30), MaxResponseContentBufferSize = 4096 };
    private static string lastAddress = "";
    private readonly Guid episodeId;
    private readonly CancellationTokenSource lifetime = new();

    public bool ProgressChanged { get; private set; }

    public Ps5EpisodeWindow(Guid episodeId, string title)
    {
        InitializeComponent();
        this.episodeId = episodeId;
        EpisodeTitle.Text = title;
        AddressBox.Text = lastAddress;
        Closed += (_, _) => lifetime.Cancel();
    }

    private HttpRequestMessage Request(HttpMethod method, string path)
    {
        var address = AddressBox.Text.Trim();
        if (!address.StartsWith("http://", StringComparison.OrdinalIgnoreCase)) address = "http://" + address;
        if (!Uri.TryCreate(address, UriKind.Absolute, out var url) || url.Scheme != "http" ||
            url.UserInfo.Length != 0 || url.AbsolutePath != "/" || url.Query.Length != 0 ||
            url.Fragment.Length != 0 || !IPAddress.TryParse(url.Host, out var ip))
            throw new InvalidOperationException("Informe o IPv4 e a porta que aparecem na TV.");

        var octets = ip.GetAddressBytes();
        if (octets.Length != 4 || !(octets[0] == 10 ||
            octets[0] == 192 && octets[1] == 168 ||
            octets[0] == 172 && octets[1] is >= 16 and <= 31 ||
            octets[0] == 169 && octets[1] == 254))
            throw new InvalidOperationException("Use o endereço IPv4 da rede local exibido no PS5.");
        var pin = PinBox.Text.Trim();
        if (pin.Length != 6 || !pin.All(char.IsAsciiDigit))
            throw new InvalidOperationException("Digite os seis números do PIN da TV.");

        var endpoint = new UriBuilder("http", ip.ToString(), url.IsDefaultPort ? 7070 : url.Port, path).Uri;
        lastAddress = endpoint.Authority;
        var request = new HttpRequestMessage(method, endpoint);
        request.Headers.Add("X-AniT-PIN", pin);
        return request;
    }

    private async void Send_Click(object sender, RoutedEventArgs e) => await RunAsync(async token =>
    {
        var profile = ProfileSettingsStore.ActiveProfileId;
        await using var context = App.OpenFreshDatabase();
        var episode = await context.Episodes.AsNoTracking()
            .Include(x => x.PlaybackProgress)
            .Include(x => x.MediaFiles).ThenInclude(x => x.LibraryRoot)
            .SingleAsync(x => x.Id == episodeId, token);
        var path = episode.MediaFiles
            .Where(x => !x.IsCloud && x.LibraryRoot is not null && x.Availability == MediaFileAvailability.Available)
            .OrderByDescending(x => x.IsPreferred)
            .Select(x => Path.Combine(x.LibraryRoot!.Path, x.RelativePath))
            .FirstOrDefault(x => Path.GetExtension(x).Equals(".mp4", StringComparison.OrdinalIgnoreCase) && File.Exists(x));
        if (path is null || ChooseFileBox.IsChecked == true)
        {
            var dialog = new Microsoft.Win32.OpenFileDialog { Title = "Escolher o MP4 compatível deste episódio", Filter = "Vídeo MP4|*.mp4" };
            if (dialog.ShowDialog(this) != true) { Status.Text = "Envio cancelado."; return; }
            path = dialog.FileName;
        }

        await using var file = File.OpenRead(path);
        if (file.Length is < 8 or > MaxBytes) throw new InvalidOperationException("O PS5 aceita arquivos MP4 de até 2 GiB.");
        var saved = episode.Status == WatchStatus.Completed ? 0 : episode.PlaybackProgress?.PositionSeconds ?? 0;
        var position = double.IsFinite(saved) ? (long)Math.Clamp(saved * 1000, 0, MaxPosition) : 0;
        using var request = Request(HttpMethod.Post, "/episodio");
        if (MessageBox.Show(this, $"Enviar {Path.GetFileName(path)} e iniciar em {FormatPosition(position)}? O envio substitui o episódio atual no destino da TV.",
                "Enviar ao PS5", MessageBoxButton.YesNo, MessageBoxImage.Question) != MessageBoxResult.Yes)
        {
            Status.Text = "Envio cancelado.";
            return;
        }

        request.Headers.Add("X-AniT-Episode", episodeId.ToString("N"));
        request.Headers.Add("X-AniT-Profile", profile.ToString("N"));
        request.Headers.Add("X-AniT-Position-Ms", position.ToString(CultureInfo.InvariantCulture));
        request.Content = new StreamContent(file);
        request.Content.Headers.ContentType = new MediaTypeHeaderValue("video/mp4");
        request.Content.Headers.ContentLength = file.Length;
        using var response = await Client.SendAsync(request, token);
        Status.Text = await ServerMessageAsync(response, token);
    });

    private async void Pull_Click(object sender, RoutedEventArgs e) => await RunAsync(async token =>
    {
        var profile = ProfileSettingsStore.ActiveProfileId;
        using var request = Request(HttpMethod.Get, "/progresso");
        using var response = await Client.SendAsync(request, token);
        var text = await ServerMessageAsync(response, token);
        var parts = text.Split(' ', StringSplitOptions.RemoveEmptyEntries);
        if (parts.Length != 4 || !Guid.TryParseExact(parts[0], "N", out var id) ||
            !Guid.TryParseExact(parts[1], "N", out var owner) ||
            !long.TryParse(parts[2], NumberStyles.None, CultureInfo.InvariantCulture, out var ms) ||
            ms is < 0 or > MaxPosition || parts[3] is not ("1" or "2"))
            throw new InvalidOperationException("O PS5 retornou um progresso inválido.");
        if (owner != profile || id != episodeId)
            throw new InvalidOperationException("Este progresso pertence a outro episódio ou perfil do AniT.");

        await using var context = App.OpenFreshDatabase();
        var existing = await context.PlaybackProgresses.AsNoTracking().SingleOrDefaultAsync(x => x.EpisodeId == id, token);
        var current = (long)((existing?.PositionSeconds ?? 0) * 1000);
        var imported = parts[3] == "2" ? "episódio concluído" : FormatPosition(ms);
        if (MessageBox.Show(this, $"PC: {FormatPosition(current)}. PS5: {imported}. Aplicar o progresso do PS5 ao episódio?",
                "Trazer progresso", MessageBoxButton.YesNo, MessageBoxImage.Question) != MessageBoxResult.Yes)
        {
            Status.Text = "Importação cancelada.";
            return;
        }
        await App.ApplyPs5ProgressAsync(id, profile, ms, parts[3] == "2", existing?.LastPlayedAt, token);
        ProgressChanged = true;
        Status.Text = "Progresso atualizado no perfil do AniT.";
    });

    private async Task RunAsync(Func<CancellationToken, Task> action)
    {
        Actions.IsEnabled = AddressBox.IsEnabled = PinBox.IsEnabled = ChooseFileBox.IsEnabled = false;
        Activity.Visibility = Visibility.Visible;
        Status.Text = "Conectando ao PS5…";
        try { await action(lifetime.Token); }
        catch (OperationCanceledException) when (lifetime.IsCancellationRequested) { }
        catch (Exception error) { Status.Text = error.Message; }
        finally
        {
            Actions.IsEnabled = AddressBox.IsEnabled = PinBox.IsEnabled = ChooseFileBox.IsEnabled = true;
            Activity.Visibility = Visibility.Collapsed;
        }
    }

    private static async Task<string> ServerMessageAsync(HttpResponseMessage response, CancellationToken token)
    {
        var message = (await response.Content.ReadAsStringAsync(token)).Trim();
        if (!response.IsSuccessStatusCode)
            throw new InvalidOperationException(string.IsNullOrEmpty(message) ? $"O PS5 respondeu HTTP {(int)response.StatusCode}." : message);
        return message;
    }

    private static string FormatPosition(long ms) => TimeSpan.FromMilliseconds(ms).ToString(@"hh\:mm\:ss");
}
