/* Small 3x5 glyphs for the transfer information on the TV. */
static void transfer_text(SDL_Surface *surface, int x, int y, int scale, const char *text)
{
    static const char alphabet[] = "0123456789.:/APHINTSVUCODBEGMFRLZ ";
    static const Uint16 patterns[] = {
        31599,11415,29671,29647,23497,31183,31215,29330,31727,31695,2,1040,4772,
        11245,27556,23533,29847,24573,29842,31183,23402,23407,31015,31599,
        27502,27566,31143,31087,24557,31140,27565,18727,29351,0
    };
    const Uint32 color = SDL_MapRGB(surface->format, 220, 238, 255);
    for (; *text; ++text, x += scale * 4) {
        const char *glyph = SDL_strchr(alphabet, *text);
        Uint16 bits = glyph ? patterns[glyph - alphabet] : 0;
        for (int i = 0; i < 15; ++i) {
            if (bits & (1u << (14 - i))) {
                SDL_Rect pixel = {x + (i % 3) * scale, y + (i / 3) * scale, scale, scale};
                SDL_FillRect(surface, &pixel, color);
            }
        }
    }
}

int anit_display_receive(SDL_Window *window, const char *address,
                         const char *pin, int usb, unsigned received)
{
    SDL_Surface *surface = SDL_GetWindowSurface(window);
    if (!surface) return failed("obter superficie do envio");
    SDL_Rect outline = {287, 285, 1346, 515};
    SDL_Rect panel = {293, 291, 1334, 503};
    SDL_FillRect(surface, &outline, SDL_MapRGB(surface->format, 98, 214, 255));
    SDL_FillRect(surface, &panel, SDL_MapRGB(surface->format, 7, 27, 56));
    transfer_text(surface, 350, 337, 9, "RECEBER EPISODIO");
    char url[48];
    SDL_snprintf(url, sizeof url, "HTTP://%s", address);
    transfer_text(surface, 350, 429, 11, url);
    char pair[18];
    SDL_snprintf(pair, sizeof pair, "PIN %s", pin);
    transfer_text(surface, 350, 547, 10, pair);
    transfer_text(surface, 350, 650, 8, usb ? "DESTINO: USB" : "DESTINO: INTERNO");
    transfer_text(surface, 350, 729, 7, received ? "ENVIO CONCLUIDO" : "CIRCULO FECHA");
    return SDL_UpdateWindowSurface(window) < 0 ? failed("apresentar envio") : 0;
}
