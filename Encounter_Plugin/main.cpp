#include <3ds.h>

#include <CTRPluginFramework.hpp>

#include <vector>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

namespace CTRPluginFramework
{
   

    // =====================================================================
    //  CAZAS Y CONTADOR
    // =====================================================================

    // Cada caza es un contador con nombre. Se guardan todas en un archivo de texto en la
    // raiz de la SD (una linea por caza: "contador|nombre"), de modo que al volver a una
    // caza recupera el ultimo valor que tenia.
    static const std::string RUTA_CAZAS     = "/cazas_pokemon.txt";
    static const std::string RUTA_CAZAS_TMP = "/cazas_pokemon.tmp";
    static const std::string RUTA_ANTIGUA   = "/contador_pokemon.txt"; // formato anterior: un solo numero
    static const std::string RUTA_HISTORIAL     = "/historial_cazas.txt";
    static const std::string RUTA_HISTORIAL_TMP = "/historial_cazas.tmp";
    static const u32 MAX_CAZAS  = 20;
    static const u32 MAX_FASES  = 50;
    static const u32 MAX_NOMBRE = 20;

    // Un shiny que aparecio durante la caza.
    struct Fase
    {
        u16         especie    = 0;
        u32         encuentros = 0;     // encuentros acumulados en ese momento
        std::string fecha;
        bool        esObjetivo = false; // era la especie objetivo de la caza
    };

    struct Caza
    {
        std::string       nombre;
        u32               cuenta   = 0;
        u16               objetivo = 0;  // numero de Pokedex nacional; 0 = caza libre
        std::string       inicio;        // "AAAA-MM-DD HH:MM"
        std::vector<Fase> fases;
    };

    // Nombres por numero de Pokedex nacional (1 a 721). Sin tildes para la fuente del overlay.
    static const char *const NOMBRES_POKEMON[722] =
    {
        "---",
        "Bulbasaur", "Ivysaur", "Venusaur", "Charmander", "Charmeleon", "Charizard", "Squirtle", "Wartortle",
        "Blastoise", "Caterpie", "Metapod", "Butterfree", "Weedle", "Kakuna", "Beedrill", "Pidgey",
        "Pidgeotto", "Pidgeot", "Rattata", "Raticate", "Spearow", "Fearow", "Ekans", "Arbok",
        "Pikachu", "Raichu", "Sandshrew", "Sandslash", "Nidoran F", "Nidorina", "Nidoqueen", "Nidoran M",
        "Nidorino", "Nidoking", "Clefairy", "Clefable", "Vulpix", "Ninetales", "Jigglypuff", "Wigglytuff",
        "Zubat", "Golbat", "Oddish", "Gloom", "Vileplume", "Paras", "Parasect", "Venonat",
        "Venomoth", "Diglett", "Dugtrio", "Meowth", "Persian", "Psyduck", "Golduck", "Mankey",
        "Primeape", "Growlithe", "Arcanine", "Poliwag", "Poliwhirl", "Poliwrath", "Abra", "Kadabra",
        "Alakazam", "Machop", "Machoke", "Machamp", "Bellsprout", "Weepinbell", "Victreebel", "Tentacool",
        "Tentacruel", "Geodude", "Graveler", "Golem", "Ponyta", "Rapidash", "Slowpoke", "Slowbro",
        "Magnemite", "Magneton", "Farfetch'd", "Doduo", "Dodrio", "Seel", "Dewgong", "Grimer",
        "Muk", "Shellder", "Cloyster", "Gastly", "Haunter", "Gengar", "Onix", "Drowzee",
        "Hypno", "Krabby", "Kingler", "Voltorb", "Electrode", "Exeggcute", "Exeggutor", "Cubone",
        "Marowak", "Hitmonlee", "Hitmonchan", "Lickitung", "Koffing", "Weezing", "Rhyhorn", "Rhydon",
        "Chansey", "Tangela", "Kangaskhan", "Horsea", "Seadra", "Goldeen", "Seaking", "Staryu",
        "Starmie", "Mr. Mime", "Scyther", "Jynx", "Electabuzz", "Magmar", "Pinsir", "Tauros",
        "Magikarp", "Gyarados", "Lapras", "Ditto", "Eevee", "Vaporeon", "Jolteon", "Flareon",
        "Porygon", "Omanyte", "Omastar", "Kabuto", "Kabutops", "Aerodactyl", "Snorlax", "Articuno",
        "Zapdos", "Moltres", "Dratini", "Dragonair", "Dragonite", "Mewtwo", "Mew", "Chikorita",
        "Bayleef", "Meganium", "Cyndaquil", "Quilava", "Typhlosion", "Totodile", "Croconaw", "Feraligatr",
        "Sentret", "Furret", "Hoothoot", "Noctowl", "Ledyba", "Ledian", "Spinarak", "Ariados",
        "Crobat", "Chinchou", "Lanturn", "Pichu", "Cleffa", "Igglybuff", "Togepi", "Togetic",
        "Natu", "Xatu", "Mareep", "Flaaffy", "Ampharos", "Bellossom", "Marill", "Azumarill",
        "Sudowoodo", "Politoed", "Hoppip", "Skiploom", "Jumpluff", "Aipom", "Sunkern", "Sunflora",
        "Yanma", "Wooper", "Quagsire", "Espeon", "Umbreon", "Murkrow", "Slowking", "Misdreavus",
        "Unown", "Wobbuffet", "Girafarig", "Pineco", "Forretress", "Dunsparce", "Gligar", "Steelix",
        "Snubbull", "Granbull", "Qwilfish", "Scizor", "Shuckle", "Heracross", "Sneasel", "Teddiursa",
        "Ursaring", "Slugma", "Magcargo", "Swinub", "Piloswine", "Corsola", "Remoraid", "Octillery",
        "Delibird", "Mantine", "Skarmory", "Houndour", "Houndoom", "Kingdra", "Phanpy", "Donphan",
        "Porygon2", "Stantler", "Smeargle", "Tyrogue", "Hitmontop", "Smoochum", "Elekid", "Magby",
        "Miltank", "Blissey", "Raikou", "Entei", "Suicune", "Larvitar", "Pupitar", "Tyranitar",
        "Lugia", "Ho-Oh", "Celebi", "Treecko", "Grovyle", "Sceptile", "Torchic", "Combusken",
        "Blaziken", "Mudkip", "Marshtomp", "Swampert", "Poochyena", "Mightyena", "Zigzagoon", "Linoone",
        "Wurmple", "Silcoon", "Beautifly", "Cascoon", "Dustox", "Lotad", "Lombre", "Ludicolo",
        "Seedot", "Nuzleaf", "Shiftry", "Taillow", "Swellow", "Wingull", "Pelipper", "Ralts",
        "Kirlia", "Gardevoir", "Surskit", "Masquerain", "Shroomish", "Breloom", "Slakoth", "Vigoroth",
        "Slaking", "Nincada", "Ninjask", "Shedinja", "Whismur", "Loudred", "Exploud", "Makuhita",
        "Hariyama", "Azurill", "Nosepass", "Skitty", "Delcatty", "Sableye", "Mawile", "Aron",
        "Lairon", "Aggron", "Meditite", "Medicham", "Electrike", "Manectric", "Plusle", "Minun",
        "Volbeat", "Illumise", "Roselia", "Gulpin", "Swalot", "Carvanha", "Sharpedo", "Wailmer",
        "Wailord", "Numel", "Camerupt", "Torkoal", "Spoink", "Grumpig", "Spinda", "Trapinch",
        "Vibrava", "Flygon", "Cacnea", "Cacturne", "Swablu", "Altaria", "Zangoose", "Seviper",
        "Lunatone", "Solrock", "Barboach", "Whiscash", "Corphish", "Crawdaunt", "Baltoy", "Claydol",
        "Lileep", "Cradily", "Anorith", "Armaldo", "Feebas", "Milotic", "Castform", "Kecleon",
        "Shuppet", "Banette", "Duskull", "Dusclops", "Tropius", "Chimecho", "Absol", "Wynaut",
        "Snorunt", "Glalie", "Spheal", "Sealeo", "Walrein", "Clamperl", "Huntail", "Gorebyss",
        "Relicanth", "Luvdisc", "Bagon", "Shelgon", "Salamence", "Beldum", "Metang", "Metagross",
        "Regirock", "Regice", "Registeel", "Latias", "Latios", "Kyogre", "Groudon", "Rayquaza",
        "Jirachi", "Deoxys", "Turtwig", "Grotle", "Torterra", "Chimchar", "Monferno", "Infernape",
        "Piplup", "Prinplup", "Empoleon", "Starly", "Staravia", "Staraptor", "Bidoof", "Bibarel",
        "Kricketot", "Kricketune", "Shinx", "Luxio", "Luxray", "Budew", "Roserade", "Cranidos",
        "Rampardos", "Shieldon", "Bastiodon", "Burmy", "Wormadam", "Mothim", "Combee", "Vespiquen",
        "Pachirisu", "Buizel", "Floatzel", "Cherubi", "Cherrim", "Shellos", "Gastrodon", "Ambipom",
        "Drifloon", "Drifblim", "Buneary", "Lopunny", "Mismagius", "Honchkrow", "Glameow", "Purugly",
        "Chingling", "Stunky", "Skuntank", "Bronzor", "Bronzong", "Bonsly", "Mime Jr.", "Happiny",
        "Chatot", "Spiritomb", "Gible", "Gabite", "Garchomp", "Munchlax", "Riolu", "Lucario",
        "Hippopotas", "Hippowdon", "Skorupi", "Drapion", "Croagunk", "Toxicroak", "Carnivine", "Finneon",
        "Lumineon", "Mantyke", "Snover", "Abomasnow", "Weavile", "Magnezone", "Lickilicky", "Rhyperior",
        "Tangrowth", "Electivire", "Magmortar", "Togekiss", "Yanmega", "Leafeon", "Glaceon", "Gliscor",
        "Mamoswine", "Porygon-Z", "Gallade", "Probopass", "Dusknoir", "Froslass", "Rotom", "Uxie",
        "Mesprit", "Azelf", "Dialga", "Palkia", "Heatran", "Regigigas", "Giratina", "Cresselia",
        "Phione", "Manaphy", "Darkrai", "Shaymin", "Arceus", "Victini", "Snivy", "Servine",
        "Serperior", "Tepig", "Pignite", "Emboar", "Oshawott", "Dewott", "Samurott", "Patrat",
        "Watchog", "Lillipup", "Herdier", "Stoutland", "Purrloin", "Liepard", "Pansage", "Simisage",
        "Pansear", "Simisear", "Panpour", "Simipour", "Munna", "Musharna", "Pidove", "Tranquill",
        "Unfezant", "Blitzle", "Zebstrika", "Roggenrola", "Boldore", "Gigalith", "Woobat", "Swoobat",
        "Drilbur", "Excadrill", "Audino", "Timburr", "Gurdurr", "Conkeldurr", "Tympole", "Palpitoad",
        "Seismitoad", "Throh", "Sawk", "Sewaddle", "Swadloon", "Leavanny", "Venipede", "Whirlipede",
        "Scolipede", "Cottonee", "Whimsicott", "Petilil", "Lilligant", "Basculin", "Sandile", "Krokorok",
        "Krookodile", "Darumaka", "Darmanitan", "Maractus", "Dwebble", "Crustle", "Scraggy", "Scrafty",
        "Sigilyph", "Yamask", "Cofagrigus", "Tirtouga", "Carracosta", "Archen", "Archeops", "Trubbish",
        "Garbodor", "Zorua", "Zoroark", "Minccino", "Cinccino", "Gothita", "Gothorita", "Gothitelle",
        "Solosis", "Duosion", "Reuniclus", "Ducklett", "Swanna", "Vanillite", "Vanillish", "Vanilluxe",
        "Deerling", "Sawsbuck", "Emolga", "Karrablast", "Escavalier", "Foongus", "Amoonguss", "Frillish",
        "Jellicent", "Alomomola", "Joltik", "Galvantula", "Ferroseed", "Ferrothorn", "Klink", "Klang",
        "Klinklang", "Tynamo", "Eelektrik", "Eelektross", "Elgyem", "Beheeyem", "Litwick", "Lampent",
        "Chandelure", "Axew", "Fraxure", "Haxorus", "Cubchoo", "Beartic", "Cryogonal", "Shelmet",
        "Accelgor", "Stunfisk", "Mienfoo", "Mienshao", "Druddigon", "Golett", "Golurk", "Pawniard",
        "Bisharp", "Bouffalant", "Rufflet", "Braviary", "Vullaby", "Mandibuzz", "Heatmor", "Durant",
        "Deino", "Zweilous", "Hydreigon", "Larvesta", "Volcarona", "Cobalion", "Terrakion", "Virizion",
        "Tornadus", "Thundurus", "Reshiram", "Zekrom", "Landorus", "Kyurem", "Keldeo", "Meloetta",
        "Genesect", "Chespin", "Quilladin", "Chesnaught", "Fennekin", "Braixen", "Delphox", "Froakie",
        "Frogadier", "Greninja", "Bunnelby", "Diggersby", "Fletchling", "Fletchinder", "Talonflame", "Scatterbug",
        "Spewpa", "Vivillon", "Litleo", "Pyroar", "Flabebe", "Floette", "Florges", "Skiddo",
        "Gogoat", "Pancham", "Pangoro", "Furfrou", "Espurr", "Meowstic", "Honedge", "Doublade",
        "Aegislash", "Spritzee", "Aromatisse", "Swirlix", "Slurpuff", "Inkay", "Malamar", "Binacle",
        "Barbaracle", "Skrelp", "Dragalge", "Clauncher", "Clawitzer", "Helioptile", "Heliolisk", "Tyrunt",
        "Tyrantrum", "Amaura", "Aurorus", "Sylveon", "Hawlucha", "Dedenne", "Carbink", "Goomy",
        "Sliggoo", "Goodra", "Klefki", "Phantump", "Trevenant", "Pumpkaboo", "Gourgeist", "Bergmite",
        "Avalugg", "Noibat", "Noivern", "Xerneas", "Yveltal", "Zygarde", "Diancie", "Hoopa",
        "Volcanion"
    };

    static const char *NombrePokemon(u16 numero)
    {
        return (numero >= 1 && numero <= 721) ? NOMBRES_POKEMON[numero] : "---";
    }

    // Fecha y hora de la consola, como "AAAA-MM-DD HH:MM".
    static std::string FechaActual(void)
    {
        time_t t = time(NULL);
        struct tm *lt = gmtime(&t);
        if (!lt)
            return "";
        char b[40];
        snprintf(b, sizeof(b), "%04d-%02d-%02d %02d:%02d",
                 lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday, lt->tm_hour, lt->tm_min);
        return std::string(b);
    }

    static std::vector<std::string> Dividir(const std::string &s, char sep)
    {
        std::vector<std::string> r;
        size_t ini = 0;
        while (true)
        {
            size_t p = s.find(sep, ini);
            if (p == std::string::npos)
            {
                r.push_back(s.substr(ini));
                break;
            }
            r.push_back(s.substr(ini, p - ini));
            ini = p + 1;
        }
        return r;
    }

    // "especie,encuentros,fecha,esObjetivo;especie,..."
    static std::string SerializarFases(const Caza &c)
    {
        std::string t;
        for (size_t i = 0; i < c.fases.size(); i++)
        {
            const Fase &f = c.fases[i];
            if (i)
                t += ";";
            t += std::to_string(f.especie) + "," + std::to_string(f.encuentros) + "," + f.fecha
               + "," + (f.esObjetivo ? "1" : "0");
        }
        return t;
    }

    static void ParsearFases(const std::string &s, std::vector<Fase> &salida)
    {
        if (s.empty())
            return;
        std::vector<std::string> items = Dividir(s, ';');
        for (size_t i = 0; i < items.size(); i++)
        {
            std::vector<std::string> p = Dividir(items[i], ',');
            if (p.size() < 4)
                continue;
            Fase f;
            f.especie    = (u16)atoi(p[0].c_str());
            f.encuentros = (u32)strtoul(p[1].c_str(), nullptr, 10);
            f.fecha      = p[2];
            f.esObjetivo = (p[3] == "1");
            salida.push_back(f);
        }
    }


    static std::vector<Caza> g_cazas;
    static int  g_activa             = 0;
    static u32  g_encuentros         = 0;     // valor vivo de la caza activa
    static bool g_visible            = true;
    static u8   g_posicion           = 3;     // 0 arriba-izq, 1 arriba-der, 2 abajo-izq, 3 abajo-der
    static bool g_conteoAuto         = false;
    static bool g_diagnostico        = false;
    static bool g_sucio              = false; // hay cambios sin guardar
    static u32  g_framesDesdeCambio  = 0;
    static bool g_combateContado     = false; // ya se conto el combate actual
    static u32  g_framesCombate      = 0;

    // ---- Utilidades de archivo ----
    static bool LeerTexto(const std::string &ruta, std::string &salida, u32 maximo = 65536)
    {
        if (!File::Exists(ruta))
            return false;

        File f;
        if (File::Open(f, ruta, File::READ) != 0)
            return false;

        u32 size = (u32)f.GetSize();
        if (size == 0 || size > maximo)
        {
            f.Close();
            return false;
        }
        salida.assign(size, '\0');
        f.Read(&salida[0], size);
        f.Close();
        return true;
    }

    // Escribe en un archivo temporal y lo renombra, para no dejar el principal a medias.
    static bool EscribirTextoSeguro(const std::string &ruta, const std::string &tmp, const std::string &texto)
    {
        File f;
        if (File::Open(f, tmp, File::RWC | File::TRUNCATE) != 0)
            return false;

        int res = f.Write(texto.data(), (u32)texto.size());
        f.Flush();
        f.Close();
        if (res != 0)
            return false;

        File::Remove(ruta);
        File::Rename(tmp, ruta);
        return true;
    }

    // Deja solo caracteres ASCII imprimibles (la fuente del overlay no pinta tildes).
    static std::string LimpiarNombre(const std::string &entrada, const std::string &porDefecto)
    {
        std::string r;
        for (char c : entrada)
        {
            unsigned char u = (unsigned char)c;
            if (u < 32 || u > 126 || c == '|')
                continue;
            r += c;
            if (r.size() >= MAX_NOMBRE)
                break;
        }
        size_t ini = r.find_first_not_of(' ');
        if (ini == std::string::npos)
            return porDefecto;
        r = r.substr(ini);
        while (!r.empty() && r[r.size() - 1] == ' ')
            r.erase(r.size() - 1);
        return r;
    }

    // ---- Guardar y cargar cazas ----
    static void GuardarCazas(void)
    {
        if (g_cazas.empty())
            return;
        if (g_activa < 0 || g_activa >= (int)g_cazas.size())
            g_activa = 0;
        g_cazas[g_activa].cuenta = g_encuentros;

        std::string t = "ACTIVA=" + std::to_string(g_activa) + "\n";
        t += "POS=" + std::to_string((int)g_posicion) + "\n";
        t += std::string("AUTO=") + (g_conteoAuto ? "1" : "0") + "\n";
        // una linea por caza: cuenta|objetivo|inicio|nombre|fases
        for (size_t i = 0; i < g_cazas.size(); i++)
        {
            const Caza &c = g_cazas[i];
            t += std::to_string(c.cuenta) + "|" + std::to_string(c.objetivo) + "|" + c.inicio + "|"
               + c.nombre + "|" + SerializarFases(c) + "\n";
        }

        if (EscribirTextoSeguro(RUTA_CAZAS, RUTA_CAZAS_TMP, t))
            g_sucio = false;
    }

    static void CargarCazas(void)
    {
        g_cazas.clear();
        g_activa = 0;
        bool migrado = false;

        std::string texto;
        if (LeerTexto(RUTA_CAZAS, texto) || LeerTexto(RUTA_CAZAS_TMP, texto))
        {
            size_t pos = 0;
            while (pos < texto.size())
            {
                size_t fin = texto.find('\n', pos);
                if (fin == std::string::npos)
                    fin = texto.size();
                std::string linea = texto.substr(pos, fin - pos);
                pos = fin + 1;
                if (!linea.empty() && linea[linea.size() - 1] == '\r')
                    linea.erase(linea.size() - 1);

                if (linea.compare(0, 7, "ACTIVA=") == 0)
                    g_activa = atoi(linea.c_str() + 7);
                else if (linea.compare(0, 4, "POS=") == 0)
                {
                    int p = atoi(linea.c_str() + 4);
                    if (p >= 0 && p <= 3)
                        g_posicion = (u8)p;
                }
                else if (linea.compare(0, 5, "AUTO=") == 0)
                    g_conteoAuto = (atoi(linea.c_str() + 5) != 0);
                else
                {
                    std::vector<std::string> p = Dividir(linea, '|');
                    if (p.size() < 2 || g_cazas.size() >= MAX_CAZAS)
                        continue;

                    Caza c;
                    c.cuenta = (u32)strtoul(p[0].c_str(), nullptr, 10);
                    std::string nombre;
                    if (p.size() >= 5)
                    {
                        // formato actual: cuenta|objetivo|inicio|nombre|fases
                        int obj = atoi(p[1].c_str());
                        c.objetivo = (obj >= 0 && obj <= 721) ? (u16)obj : 0;
                        c.inicio   = p[2];
                        nombre     = p[3];
                        ParsearFases(p[4], c.fases);
                    }
                    else
                        nombre = p[1]; // formato anterior: cuenta|nombre

                    c.nombre = LimpiarNombre(nombre, "Caza " + std::to_string(g_cazas.size() + 1));
                    g_cazas.push_back(c);
                }
            }
        }

        if (g_cazas.empty())
        {
            // Primera vez: se migra el contador del formato anterior a una caza llamada "Caza 1".
            u32 antiguo = 0;
            std::string t2;
            if (LeerTexto(RUTA_ANTIGUA, t2))
                antiguo = (u32)strtoul(t2.c_str(), nullptr, 10);

            Caza c;
            c.nombre = "Caza 1";
            c.cuenta = antiguo;
            c.inicio = FechaActual();
            g_cazas.push_back(c);
            g_activa = 0;
            migrado  = true;
        }

        if (g_activa < 0 || g_activa >= (int)g_cazas.size())
            g_activa = 0;
        g_encuentros = g_cazas[g_activa].cuenta;

        if (migrado)
            GuardarCazas();
    }

    static void MarcarCambio(void)
    {
        g_sucio = true;
        g_framesDesdeCambio = 0;
    }

    // Unico punto por donde entra un encuentro nuevo.
    static void RegistrarEncuentro(u16 especie = 0, u32 cantidad = 1)
    {
        (void)especie; // se usara para el historial por especie
        g_encuentros += cantidad;
        MarcarCambio();
    }

    static void QuitarEncuentro(void)
    {
        if (g_encuentros > 0)
        {
            g_encuentros--;
            MarcarCambio();
        }
    }

    // =================================================================
    //  FASE 2 (PASO 1): LECTURA DEL RIVAL, SOLO LECTURA
    //  Direcciones de Pokemon Omega Ruby / Alpha Sapphire, tomadas como
    //  referencia del trabajo de la comunidad. NO escribe en memoria.
    // =================================================================
    static const u32 ADDR_ESTADO_BATALLA = 0x081FB478; // vale 0x40001 durante un combate
    static const u32 ESTADO_EN_COMBATE   = 0x40001;
    static const u32 ADDR_RIVAL          = 0x081FEEC8; // primer Pokemon rival (formato PK6)
    // Desplazamientos dentro de la ficha PK6 YA DESCIFRADA (formato publico de Gen 6)
    static const u32 PK6_ESPECIE = 0x08;  // u16
    static const u32 PK6_TID     = 0x0C;  // u16
    static const u32 PK6_SID     = 0x0E;  // u16
    static const u32 PK6_PID     = 0x18;  // u32
    static const u32 PK6_OT      = 0xB0;  // nombre del entrenador original (primer u16); 0 = vacio
    static const u32 PK6_AMISTAD = 0xCA;  // amistad con el entrenador original (u8)
    static const u32 PK6_LUGAR   = 0xDA;  // lugar de captura (u16)
    static const u32 PK6_BOLA    = 0xDC;  // bola (u8)
    static const u32 PK6_NVCAPT  = 0xDD;  // nivel de captura (u8)
    static const u32 PK6_VERSION = 0xDF;  // juego de origen (u8)
    static const u32 PK6_IDIOMA  = 0xE3;  // idioma (u8)
    static const u32 PK6_TAM     = 232;   // bytes cifrados de una ficha
    static const u32 RIVAL_PASO  = 0x1E4; // separacion entre huecos de rival en memoria

    // Orden de los 4 bloques de 56 bytes segun el valor de mezcla (formato publico de PK6)
    static const u8 PK6_ORDEN[24][4] =
    {
        {0,1,2,3}, {0,1,3,2}, {0,2,1,3}, {0,3,1,2}, {0,2,3,1}, {0,3,2,1},
        {1,0,2,3}, {1,0,3,2}, {2,0,1,3}, {3,0,1,2}, {2,0,3,1}, {3,0,2,1},
        {1,2,0,3}, {1,3,0,2}, {2,1,0,3}, {3,1,0,2}, {2,3,0,1}, {3,2,0,1},
        {1,2,3,0}, {1,3,2,0}, {2,1,3,0}, {3,1,2,0}, {2,3,1,0}, {3,2,1,0}
    };

    struct InfoRival
    {
        bool enCombate = false;
        u32  ec        = 0;     // constante de cifrado en bruto (para diagnostico)
        bool fichaOk   = false; // el primer hueco se descifro y paso el checksum
        u16  especie   = 0;
        u32  pid       = 0;
        bool shiny     = false;
        bool tieneOT   = false;
        bool esEntrenador = false; // amistad del entrenador original = 255 (los Pokemon de entrenadores)
        u8   huecos    = 0;     // huecos (0..6) con una ficha valida
        bool hayShiny  = false; // algun rival salvaje (de cualquier hueco) es shiny
        u16  especieShiny = 0;
        // Campos en bruto, solo para diagnostico (buscar que distingue salvaje de entrenador)
        u16  tid = 0, sid = 0, ot0 = 0, lugar = 0;
        u8   bola = 0, nvCapt = 0, version = 0, idioma = 0, amistad = 0;
    };

    // Copia una ficha PK6 cifrada de la memoria del juego y la deja descifrada y
    // ordenada en 'salida' (PK6_TAM bytes). Devuelve true solo si el checksum cuadra
    // y la especie es valida. Solo LEE memoria.
    static bool LeerFichaPK6(u32 direccion, u8 *salida)
    {
        u8 cifrado[PK6_TAM];
        if (!Process::CopyMemory(cifrado, (const void *)direccion, PK6_TAM))
            return false;

        u32 ec;
        memcpy(&ec, cifrado, 4);
        u32 mezcla  = ((ec >> 13) & 0x1F) % 24;
        u32 semilla = ec;

        // 1) Descifrar con el generador congruencial lineal, de 2 en 2 bytes
        for (u32 i = 8; i < PK6_TAM; i += 2)
        {
            semilla = 0x41C64E6D * semilla + 0x6073;
            cifrado[i]     ^= (u8)(semilla >> 16);
            cifrado[i + 1] ^= (u8)(semilla >> 24);
        }

        // 2) Reordenar los 4 bloques de 56 bytes
        memcpy(salida, cifrado, 8);
        for (u32 b = 0; b < 4; b++)
            memcpy(salida + 8 + 56 * b, cifrado + 8 + 56 * PK6_ORDEN[mezcla][b], 56);

        // 3) Comprobaciones: sanity = 0 y checksum = suma de los u16 de 0x08 a 0xE7
        u16 sanity, checksum;
        memcpy(&sanity, salida + 4, 2);
        memcpy(&checksum, salida + 6, 2);

        u16 suma = 0;
        for (u32 i = 8; i < PK6_TAM; i += 2)
        {
            u16 v;
            memcpy(&v, salida + i, 2);
            suma += v;
        }

        u16 especie;
        memcpy(&especie, salida + PK6_ESPECIE, 2);

        return sanity == 0 && suma == checksum && especie >= 1 && especie <= 721;
    }

    static InfoRival LeerRival(void)
    {
        InfoRival r;

        u32 estado = 0;
        if (!Process::Read32(ADDR_ESTADO_BATALLA, estado) || estado != ESTADO_EN_COMBATE)
            return r;
        r.enCombate = true;
        Process::Read32(ADDR_RIVAL, r.ec);

        u8 ficha[PK6_TAM];
        for (u32 i = 0; i < 6; i++)
        {
            if (!LeerFichaPK6(ADDR_RIVAL + i * RIVAL_PASO, ficha))
                continue;
            r.huecos++;

            u16 sp, tid, sid;
            u32 pid;
            memcpy(&sp, ficha + PK6_ESPECIE, 2);
            memcpy(&pid, ficha + PK6_PID, 4);
            memcpy(&tid, ficha + PK6_TID, 2);
            memcpy(&sid, ficha + PK6_SID, 2);
            bool shiny      = (u16)(tid ^ sid ^ (u16)pid ^ (u16)(pid >> 16)) < 16;
            bool entrenador = (ficha[PK6_AMISTAD] == 0xFF);

            // En una horda el shiny puede estar en cualquiera de los huecos.
            if (shiny && !entrenador && !r.hayShiny)
            {
                r.hayShiny     = true;
                r.especieShiny = sp;
            }

            if (i != 0)
                continue;

            // El primer hueco es el que se muestra en el diagnostico.
            r.especie = sp;
            r.pid     = pid;
            r.tid     = tid;
            r.sid     = sid;
            memcpy(&r.ot0, ficha + PK6_OT, 2);
            memcpy(&r.lugar, ficha + PK6_LUGAR, 2);
            r.bola    = ficha[PK6_BOLA];
            r.nvCapt  = ficha[PK6_NVCAPT];
            r.version = ficha[PK6_VERSION];
            r.idioma  = ficha[PK6_IDIOMA];
            r.amistad = ficha[PK6_AMISTAD];

            r.fichaOk = true;
            r.tieneOT = (r.ot0 != 0);
            // Los Pokemon de los entrenadores tienen amistad 255; los salvajes, la base de su
            // especie (ningun Pokemon sale de fabrica con 255). Visto en 3 entrenadores y 2 salvajes.
            r.esEntrenador = (r.amistad == 0xFF);
            r.shiny   = shiny;
        }
        return r;
    }

    // ---- Analisis de cada combate (conteo automatico y deteccion de shiny) ----
    // Un shiny salvaje se anota en la caza activa: como "objetivo" si es la especie que buscas,
    // o como fase si es otra. El contador no se detiene.
    static void ProcesarShiny(u16 especie)
    {
        Caza &c = g_cazas[g_activa];

        Fase f;
        f.especie    = especie;
        f.encuentros = g_encuentros;
        f.fecha      = FechaActual();
        f.esObjetivo = (c.objetivo != 0 && especie == c.objetivo);
        c.fases.push_back(f);
        if (c.fases.size() > MAX_FASES)
            c.fases.erase(c.fases.begin());

        std::string aviso = f.esObjetivo ? "SHINY OBJETIVO: "
                          : (c.objetivo != 0 ? "SHINY (fase): " : "SHINY: ");
        OSD::Notify(aviso + NombrePokemon(especie));
        GuardarCazas(); // momento importante: se guarda enseguida
    }

    // Se evalua una vez por combate, unos frames despues de empezar para que carguen todos los rivales.
    // Los combates de entrenador se ignoran (amistad 255). Salvaje normal = 1, horda = 5.
    static void AnalizarCombate(void)
    {
        u32 estado = 0;
        bool enCombate = Process::Read32(ADDR_ESTADO_BATALLA, estado) && estado == ESTADO_EN_COMBATE;

        if (!enCombate)
        {
            g_combateContado = false;
            g_framesCombate  = 0;
            return;
        }
        if (g_combateContado || ++g_framesCombate < 20) // ~0.3 s
            return;

        InfoRival r = LeerRival();
        if (!r.fichaOk)
            return; // todavia no cargado, se reintenta el proximo frame

        g_combateContado = true;
        if (r.esEntrenador)
            return;

        if (g_conteoAuto && r.huecos >= 1 && r.huecos <= 5)
            RegistrarEncuentro(r.especie, r.huecos);
        if (r.hayShiny)
            ProcesarShiny(r.especieShiny);
    }

    static void AlternarConteoAuto(MenuEntry *entry)
    {
        g_conteoAuto = !g_conteoAuto;
        g_combateContado = true; // no contar el combate en curso al activarlo
        GuardarCazas();          // se recuerda la opcion para la proxima vez
        OSD::Notify(g_conteoAuto ? "Conteo automatico: ON" : "Conteo automatico: OFF");
    }

    static void AlternarDiagnostico(MenuEntry *entry)
    {
        g_diagnostico = !g_diagnostico;
        OSD::Notify(g_diagnostico ? "Diagnostico del rival: ON" : "Diagnostico del rival: OFF");
    }

    // ---- Overlay (pantalla superior) ----
    static bool DibujarOverlay(const Screen &screen)
    {
        if (!screen.IsTop)
            return false;

        bool dibujado = false;

        if (g_visible && !g_cazas.empty())
        {
            std::string texto = g_cazas[g_activa].nombre + ": " + std::to_string(g_encuentros);
            if (g_conteoAuto)
                texto += " [AUTO]";

            u32 ancho = (u32)texto.size() * 6 + 8;
            u32 x = (g_posicion == 1 || g_posicion == 3) ? 400 - ancho - 4 : 4;
            u32 y = (g_posicion >= 2) ? 240 - 16 - 4 : 4;

            screen.DrawRect(x, y, ancho, 16, Color::Black);
            screen.Draw(texto, x + 4, y + 4, Color::White, Color::Black);
            dibujado = true;
        }

        if (g_diagnostico)
        {
            // Se refresca cada 10 frames para no frenar el juego.
            static InfoRival r;
            static u32 refresco = 0;
            if (refresco++ % 10 == 0)
                r = LeerRival();

            char l1[48], l2[48], l3[48], l4[56], l5[56];
            snprintf(l1, sizeof(l1), "Combate: %s  Huecos: %u", r.enCombate ? "SI" : "NO", (unsigned)r.huecos);
            if (r.fichaOk)
            {
                snprintf(l2, sizeof(l2), "Especie: %u  PID: %08X", (unsigned)r.especie, (unsigned)r.pid);
                snprintf(l3, sizeof(l3), "Shiny: %s  Tipo: %s",
                         r.shiny ? "SI" : "no", r.esEntrenador ? "ENTRENADOR" : "salvaje");
                snprintf(l4, sizeof(l4), "TID:%04X SID:%04X OT:%04X Ami:%02X",
                         (unsigned)r.tid, (unsigned)r.sid, (unsigned)r.ot0, (unsigned)r.amistad);
                snprintf(l5, sizeof(l5), "Bola:%02X NvC:%02X Lug:%04X Ver:%02X Idi:%02X",
                         (unsigned)r.bola, (unsigned)r.nvCapt, (unsigned)r.lugar,
                         (unsigned)r.version, (unsigned)r.idioma);
            }
            else
            {
                snprintf(l2, sizeof(l2), "Ficha no valida  EC: %08X", (unsigned)r.ec);
                snprintf(l3, sizeof(l3), " ");
                snprintf(l4, sizeof(l4), " ");
                snprintf(l5, sizeof(l5), " ");
            }

            screen.DrawRect(4, 24, 260, 54, Color::Black);
            screen.Draw(l1, 8, 26, Color::White, Color::Black);
            screen.Draw(l2, 8, 36, Color::White, Color::Black);
            screen.Draw(l3, 8, 46, Color::White, Color::Black);
            screen.Draw(l4, 8, 56, Color::White, Color::Black);
            screen.Draw(l5, 8, 66, Color::White, Color::Black);
            dibujado = true;
        }

        return dibujado;
    }

    // Se ejecuta cada frame mientras la entrada este activada.
    //   L+Arriba     : +1
    //   L+Abajo      : -1
    //   L+Derecha    : +5 (horda)
    //   L+Izquierda  : mostrar / ocultar overlay
    // Si R tambien esta pulsado (soft reset L+R+Start...) se ignora todo.
    static void FuncionContador(MenuEntry *entry)
    {
        AnalizarCombate();

        if (Controller::IsKeyDown(Key::L) && !Controller::IsKeyDown(Key::R))
        {
            if (Controller::IsKeyPressed(Key::DPadUp))
                RegistrarEncuentro();
            else if (Controller::IsKeyPressed(Key::DPadDown))
                QuitarEncuentro();
            else if (Controller::IsKeyPressed(Key::DPadRight))
                RegistrarEncuentro(0, 5);
            else if (Controller::IsKeyPressed(Key::DPadLeft))
                g_visible = !g_visible;
        }

        // Escribir en la SD desde el hilo del juego puede causar tirones.
        // Esperamos ~5 s sin cambios (300 frames) antes de guardar.
        if (g_sucio && ++g_framesDesdeCambio >= 300)
            GuardarCazas();
    }

    // ---- Gestion de cazas (menu) ----
    static std::vector<std::string> NombresCazas(void)
    {
        std::vector<std::string> n;
        for (size_t i = 0; i < g_cazas.size(); i++)
        {
            u32 valor = ((int)i == g_activa) ? g_encuentros : g_cazas[i].cuenta;
            n.push_back(std::string((int)i == g_activa ? "* " : "  ") + g_cazas[i].nombre
                        + " - " + std::to_string(valor));
        }
        return n;
    }

    static void CambiarCaza(MenuEntry *entry)
    {
        Keyboard kb("Elige la caza (* = activa):");
        kb.Populate(NombresCazas());
        int idx = kb.Open();
        if (idx < 0 || idx >= (int)g_cazas.size() || idx == g_activa)
            return;

        g_cazas[g_activa].cuenta = g_encuentros;
        g_activa = idx;
        g_encuentros = g_cazas[g_activa].cuenta;
        GuardarCazas();
        OSD::Notify("Caza activa: " + g_cazas[g_activa].nombre);
    }

    // Pide un numero de Pokedex (0 = libre). Devuelve false si se cancela.
    static bool PedirObjetivo(u32 &obj)
    {
        Keyboard kb("Numero de Pokedex del objetivo (0 = libre):");
        kb.IsHexadecimal(false);
        if (kb.Open(obj) != 0)
            return false;
        if (obj > 721)
            obj = 0;
        if (obj != 0)
        {
            std::string m = "Objetivo: #" + std::to_string(obj) + " " + NombrePokemon((u16)obj) + "\nEs correcto?";
            if (!MessageBox("Objetivo de la caza", m, DialogType::DialogYesNo)())
                return false;
        }
        return true;
    }

    static void NuevaCaza(MenuEntry *entry)
    {
        if (g_cazas.size() >= MAX_CAZAS)
        {
            MessageBox("Cazas", "Has llegado al maximo de 20 cazas.\nBorra alguna antes.", DialogType::DialogOk)();
            return;
        }

        u32 obj = 0;
        if (!PedirObjetivo(obj))
            return;

        std::string nombre;
        Keyboard kb("Nombre de la nueva caza:");
        if (kb.Open(nombre, obj ? std::string(NombrePokemon((u16)obj)) : std::string("")) != 0)
            return;

        Caza c;
        c.nombre   = LimpiarNombre(nombre, obj ? std::string(NombrePokemon((u16)obj))
                                               : "Caza " + std::to_string(g_cazas.size() + 1));
        c.cuenta   = 0;
        c.objetivo = (u16)obj;
        c.inicio   = FechaActual();

        g_cazas[g_activa].cuenta = g_encuentros;
        g_cazas.push_back(c);
        g_activa = (int)g_cazas.size() - 1;
        g_encuentros = 0;
        GuardarCazas();
        OSD::Notify("Nueva caza: " + c.nombre);
    }

    static void FijarObjetivo(MenuEntry *entry)
    {
        u32 obj = g_cazas[g_activa].objetivo;
        if (!PedirObjetivo(obj))
            return;

        g_cazas[g_activa].objetivo = (u16)obj;
        GuardarCazas();
        OSD::Notify(obj ? std::string("Objetivo: ") + NombrePokemon((u16)obj) : std::string("Caza libre (sin objetivo)"));
    }

    static void VerCaza(MenuEntry *entry)
    {
        const Caza &c = g_cazas[g_activa];

        std::string t = "Nombre: " + c.nombre + "\n";
        t += "Objetivo: " + (c.objetivo ? "#" + std::to_string(c.objetivo) + " " + NombrePokemon(c.objetivo)
                                        : std::string("libre")) + "\n";
        t += "Encuentros: " + std::to_string(g_encuentros) + "\n";
        if (!c.inicio.empty())
            t += "Inicio: " + c.inicio + "\n";
        t += "Shinies: " + std::to_string(c.fases.size());

        size_t desde = c.fases.size() > 4 ? c.fases.size() - 4 : 0;
        for (size_t i = desde; i < c.fases.size(); i++)
        {
            const Fase &f = c.fases[i];
            t += "\n" + std::string(f.esObjetivo ? "[OBJ] " : "- ") + NombrePokemon(f.especie)
               + " (" + std::to_string(f.encuentros) + ")";
        }
        MessageBox("Caza activa", t, DialogType::DialogOk)();
    }

    static void RenombrarCaza(MenuEntry *entry)
    {
        std::string nombre;
        Keyboard kb("Nuevo nombre de la caza:");
        if (kb.Open(nombre, g_cazas[g_activa].nombre) != 0)
            return;

        g_cazas[g_activa].nombre = LimpiarNombre(nombre, g_cazas[g_activa].nombre);
        GuardarCazas();
    }

    // Quita una caza de la lista. Si es la unica, deja una vacia nueva.
    static void EliminarCaza(int idx)
    {
        g_cazas[g_activa].cuenta = g_encuentros;

        if (g_cazas.size() == 1)
        {
            Caza nueva;
            nueva.nombre = "Caza 1";
            nueva.inicio = FechaActual();
            g_cazas[0] = nueva;
            g_activa = 0;
        }
        else
        {
            g_cazas.erase(g_cazas.begin() + idx);
            if (idx < g_activa)
                g_activa--;
            else if (idx == g_activa)
                g_activa = 0;
            if (g_activa >= (int)g_cazas.size())
                g_activa = (int)g_cazas.size() - 1;
        }
        g_encuentros = g_cazas[g_activa].cuenta;
        GuardarCazas();
    }

    static void BorrarCaza(MenuEntry *entry)
    {
        if (g_cazas.size() <= 1)
        {
            MessageBox("Cazas", "No se puede borrar la unica caza.", DialogType::DialogOk)();
            return;
        }

        Keyboard kb("Que caza quieres BORRAR?");
        kb.Populate(NombresCazas());
        int idx = kb.Open();
        if (idx < 0 || idx >= (int)g_cazas.size())
            return;

        u32 valor = (idx == g_activa) ? g_encuentros : g_cazas[idx].cuenta;
        std::string msg = "Borrar \"" + g_cazas[idx].nombre + "\" (" + std::to_string(valor)
                        + " encuentros)?\nNo se puede deshacer.";
        if (!MessageBox("Borrar caza", msg, DialogType::DialogYesNo)())
            return;

        EliminarCaza(idx);
        OSD::Notify("Caza activa: " + g_cazas[g_activa].nombre);
    }

    // Guarda la ficha de la caza activa en el historial (para la app homebrew) y la quita de la lista.
    // Una linea por ficha: nombre|objetivo|encuentros|inicio|fin|fases
    static void FinalizarCaza(MenuEntry *entry)
    {
        Caza &c = g_cazas[g_activa];

        std::string msg = "Finalizar \"" + c.nombre + "\" con " + std::to_string(g_encuentros) + " encuentros?";
        if (c.objetivo)
            msg += "\nObjetivo: " + std::string(NombrePokemon(c.objetivo));
        msg += "\nSe guarda la ficha y la caza sale de la lista.";
        if (!MessageBox("Finalizar caza", msg, DialogType::DialogYesNo)())
            return;

        c.cuenta = g_encuentros;
        std::string linea = c.nombre + "|" + std::to_string(c.objetivo) + "|" + std::to_string(c.cuenta) + "|"
                          + c.inicio + "|" + FechaActual() + "|" + SerializarFases(c) + "\n";

        std::string historial;
        LeerTexto(RUTA_HISTORIAL, historial, 262144);
        historial += linea;
        if (!EscribirTextoSeguro(RUTA_HISTORIAL, RUTA_HISTORIAL_TMP, historial))
        {
            MessageBox("Error", "No se pudo guardar la ficha en la SD.\nLa caza NO se ha borrado.", DialogType::DialogOk)();
            return;
        }

        std::string nombre = c.nombre;
        EliminarCaza(g_activa);
        OSD::Notify("Ficha guardada: " + nombre);
    }

    // ---- Ajustes del contador (menu) ----
    static void ReiniciarContador(MenuEntry *entry)
    {
        std::string msg = "Poner a 0 la caza \"" + g_cazas[g_activa].nombre + "\"?\n(Valor actual: "
                        + std::to_string(g_encuentros) + ")";
        if (MessageBox("Reiniciar", msg, DialogType::DialogYesNo)())
        {
            g_encuentros = 0;
            GuardarCazas();
        }
    }

    static void FijarValor(MenuEntry *entry)
    {
        u32 valor = g_encuentros;
        Keyboard kb("Valor del contador:");
        kb.IsHexadecimal(false); // por defecto el teclado numerico es hexadecimal
        if (kb.Open(valor) == 0)
        {
            g_encuentros = valor;
            GuardarCazas();
        }
    }

    static void CambiarPosicion(MenuEntry *entry)
    {
        static const char *nombres[4] = { "arriba izquierda", "arriba derecha", "abajo izquierda", "abajo derecha" };
        g_posicion = (u8)((g_posicion + 1) % 4);
        GuardarCazas();
        OSD::Notify(std::string("Contador: ") + nombres[g_posicion]);
    }

    // =====================================================================
    //  PUNTOS DE ENTRADA DEL PLUGIN
    // =====================================================================

   
    // Se llama antes de main y antes de que arranque el juego.
    void    PatchProcess(FwkSettings &settings)
    {
        (void)settings;
    }

    // Se llama al cerrar el proceso: guarda lo que quede pendiente.
    void    OnProcessExit(void)
    {
        if (g_sucio)
            GuardarCazas();
    }

    void    InitMenu(PluginMenu &menu)
    {
        MenuEntry *contador = new MenuEntry("Contador de encuentros", FuncionContador,
            "L+Arriba: +1\nL+Abajo: -1\nL+Derecha: +5\nL+Izquierda: mostrar/ocultar");
        menu += contador;
        contador->Enable(); // activado desde el arranque

        MenuFolder *cazas = new MenuFolder("Cazas", "Cada caza tiene su propio contador y lo recuerda.");
        *cazas += new MenuEntry("Cambiar de caza", nullptr, CambiarCaza,
            "Elige otra caza. Recupera el ultimo valor que tenia.");
        *cazas += new MenuEntry("Ver caza activa", nullptr, VerCaza,
            "Muestra el objetivo, los encuentros y los shinies de la caza.");
        *cazas += new MenuEntry("Nueva caza", nullptr, NuevaCaza,
            "Pide el numero de Pokedex del objetivo (0 = libre) y un nombre.");
        *cazas += new MenuEntry("Fijar objetivo", nullptr, FijarObjetivo,
            "Cambia el Pokemon objetivo de la caza activa.");
        *cazas += new MenuEntry("Finalizar caza", nullptr, FinalizarCaza,
            "Guarda la ficha en el historial de la SD y quita la caza de la lista.");
        *cazas += new MenuEntry("Renombrar caza activa", nullptr, RenombrarCaza,
            "Solo letras sin tildes, numeros y simbolos basicos.");
        *cazas += new MenuEntry("Borrar caza", nullptr, BorrarCaza,
            "Pide confirmacion. No se puede deshacer.");
        menu += cazas;

        menu += new MenuEntry("Conteo automatico", nullptr, AlternarConteoAuto,
            "Suma 1 por encuentro salvaje y 5 por horda. Ignora los combates de entrenador.");
        menu += new MenuEntry("Fijar valor manualmente", nullptr, FijarValor,
            "Escribe el numero de encuentros de la caza activa.");
        menu += new MenuEntry("Reiniciar contador a 0", nullptr, ReiniciarContador,
            "Pide confirmacion antes de borrar.");
        menu += new MenuEntry("Posicion del contador", nullptr, CambiarPosicion,
            "Cambia entre las 4 esquinas de la pantalla superior.");
        menu += new MenuEntry("Diagnostico del rival", nullptr, AlternarDiagnostico,
            "Muestra en combate la especie, el PID y si es shiny. Solo lee memoria. Puede frenar un poco el juego.");
    }

    int     main(void)
    {
        CargarCazas();

        // Dibuja el overlay cada frame
        OSD::Run(DibujarOverlay);

        PluginMenu *menu = new PluginMenu("Encounter Counter", 0, 3, 0,
                                            "Contador de encuentros y cazas para Pokemon Omega Ruby.");

         
        //Sincronizar el menú con el evento de fotogramas
        menu->SynchronizeWithFrame(true);

        // Inicializar nuestras entradas de menú y carpetas
        InitMenu(*menu);

        // Menú de inicio y bucle principal
        menu->Run();

        delete menu;

        // Salir del Plugin
        return (0);
    }
}