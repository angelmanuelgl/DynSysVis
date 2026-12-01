/*
 * proyecto: DynSysVis RT -- SIR Estocastico: Determinista vs Monte Carlo
 *
 * Comparativa entre el SIR clasico y su version con ruido en la transmision.
 * Con el mismo estado inicial, el determinista traza una unica curva; las
 * trayectorias estocasticas se separan y, con poblaciones pequenas, algunas
 * brotes se extinguen antes de llegar al pico.
 *
 * Layout:
 *   +--------+--------+--------+--------+
 *   | 3D     | 3D     | 3D     | 3D     |   Atractor (S, I, R)
 *   | (S,I,R)| (S,I,R)| (S,I,R)| (S,I,R)|
 *   +--------+--------+--------+--------+
 *   | fSI    | fSI    | fSR    | fSR    |   Planos de fase
 *   +--------+--------+--------+--------+
 *   | tS     | tS     | tI     | tI     |   Series de tiempo
 *   +--------+--------+--------+--------+
 *   | cmp    | cmp    | tR     | pie    |
 *   +--------+--------+--------+--------+
 */

#include <SFML/Graphics.hpp>
#include <cmath>
#include <algorithm>
#include <string>
#include <vector>

#include "DynSysVis.hpp"


// =============================================================================
//  PALETA LOCAL -- pizarra, terracota y salvia (distinta a la de Lotka-Volterra)
// =============================================================================
namespace Tema {
    const sf::Color fondoDown (21, 24, 29);     // fondo base
    const sf::Color fondoUp   (30, 35, 43);     // superficie
    const sf::Color texto     (228, 231, 235);  // texto principal
    const sf::Color textoSec  (152, 162, 174);  // texto secundario
    const sf::Color acento    (184, 138, 78);   // ocre tostado
    const sf::Color colS      (111, 143, 175);  // susceptibles: pizarra azul
    const sf::Color colI      (184, 100, 79);   // infectados: terracota
    const sf::Color colR      (138, 166, 127);  // recuperados: salvia
    const sf::Color colIL     (214, 150, 130);  // terracota clara (inicio del degradado)
    const sf::Color alerta    (176, 70, 70);    // brote severo
    const sf::Color neutro    (124, 132, 144);  // final del degradado Monte Carlo
}


// =============================================================================
//  CONSTANTES
// =============================================================================
static constexpr int   NUM_STO = 8;        // trayectorias Monte Carlo
static constexpr float N_TOTAL = 1000.0f;  // poblacion total
static constexpr float I0_BASE = 10.0f;    // infectados iniciales por defecto


// =============================================================================
//  MAIN
// =============================================================================
int main() {

    // --- Init -----------------------------------------------------------------
    dsv::Color::cargar("assets/config/colores.txt");
    sf::RenderWindow window;
    dsv::Sistema::inicializarVentana(window,
        "DynSysVis RT -- SIR Estocastico: Determinista vs Monte Carlo");

    using SIRdet = dsv::mod::SIR_Model;
    using SIRsto = dsv::mod::StochasticSIR_Model;


    // =========================================================================
    //  MODELOS BASE
    //  Beta y gamma se controlan desde el panel del modelo determinista y se
    //  copian al estocastico en cada tick. sigma solo existe en el estocastico.
    // =========================================================================
    dsv::mod::SIR_Model modeloDet;
    modeloDet.beta  = 0.3f;
    modeloDet.gamma = 0.05f;

    dsv::mod::StochasticSIR_Model modeloSto;
    modeloSto.beta  = modeloDet.beta;
    modeloSto.gamma = modeloDet.gamma;
    modeloSto.sigma = 0.10f;

    float I0_ctrl = I0_BASE;


    // =========================================================================
    //  INSTANCIAS
    // =========================================================================
    dsv::mod::Instance<SIRdet> instDet;
    instDet.model_ref.vincular(modeloDet);

    std::vector<dsv::mod::Instance<SIRsto>> simsSto(NUM_STO);
    for (auto& s : simsSto)
        s.model_ref.vincular(modeloSto);

    // Mismo estado inicial para todas las instancias
    auto initSims = [&]() {
        const float I_ini = I0_ctrl;
        const float S_ini = N_TOTAL - I_ini;

        instDet.state[SIRdet::S] = S_ini;
        instDet.state[SIRdet::I] = I_ini;
        instDet.state[SIRdet::R] = 0.0f;
        instDet.t = 0.0f;

        for (auto& s : simsSto) {
            s.state[SIRsto::S] = S_ini;
            s.state[SIRsto::I] = I_ini;
            s.state[SIRsto::R] = 0.0f;
            s.t = 0.0f;
        }
    };
    initSims();


    // =========================================================================
    //  PALETA
    //  Determinista --> colores solidos
    //  Monte Carlo  --> degradado terracota -> gris (incertidumbre)
    // =========================================================================
    std::vector<sf::Color> paletaMC(NUM_STO);
    for (int i = 0; i < NUM_STO; ++i)
        paletaMC[i] = dsv::Color::interpolarColores(
            Tema::colIL, Tema::neutro,
            static_cast<float>(i) / (NUM_STO - 1));


    // =========================================================================
    //  LAYOUT Y TABLERO
    // =========================================================================
    dsv::Layout miLayout = {
        "3d  3d  3d  3d  fSI fSI fSR fSR",
        "3d  3d  3d  3d  fSI fSI fSR fSR",
        "tS  tS  tS  tS  tI  tI  tI  tI",
        "cmp cmp cmp cmp tR  tR  pie pie",
        "cmp cmp cmp cmp tR  tR  pie pie",
    };
    dsv::Tablero tablero(window, miLayout, Tema::fondoUp, Tema::fondoDown);


    // =========================================================================
    //  GRAFICA 3D -- atractor en (S, I, R)
    //  Determinista en blanco y Monte Carlo en degradado.
    // =========================================================================
    dsv::Vista<dsv::Grafica3D> fase3D =
        tablero.add<dsv::Grafica3D>(
            "Trayectorias en (S, I, R) -- Determinista vs Monte Carlo",
            Tema::acento, "3d");

    fase3D.objeto.getEjes().setLimites(0.0f, N_TOTAL);
    fase3D.objeto.getEjes().colorX = Tema::colS;
    fase3D.objeto.getEjes().colorY = Tema::colI;
    fase3D.objeto.getEjes().colorZ = Tema::colR;

    {
        auto& g = fase3D.objeto.getGestor();
        g.setMaxPointsSeries(3000);
        g.setGrosorSeries(1.4f);
        g.setDifuminadoSeries(true);
        g.setAdelgazadoSeries(false);
        g.agregarSerie("Det", Tema::texto);
        for (int i = 0; i < NUM_STO; ++i)
            g.agregarSerie("MC" + std::to_string(i), paletaMC[i]);
    }


    // =========================================================================
    //  FASE S vs I -- agotamiento de susceptibles
    //  El brote avanza hacia la izquierda; las trayectorias que se extinguen
    //  se quedan en el eje S sin llegar a bajar I a cero.
    // =========================================================================
    dsv::Vista<dsv::EspacioFase2D> faseSI =
        tablero.add<dsv::EspacioFase2D>(
            "Fase S vs I -- agotamiento de susceptibles",
            Tema::colS, "fSI", Tema::colI);

    faseSI->activarSeguimiento(false);
    faseSI->activarAutoescalado(true);
    faseSI->ponerDesvanecido(true);
    faseSI->ponerCabeza(true);
    faseSI->configurarMaxPoints(3000);

    faseSI->agregarSerie("Det", Tema::texto);
    for (int i = 0; i < NUM_STO; ++i)
        faseSI->agregarSerie("SI" + std::to_string(i), paletaMC[i]);


    // =========================================================================
    //  FASE S vs R
    // =========================================================================
    dsv::Vista<dsv::EspacioFase2D> faseSR =
        tablero.add<dsv::EspacioFase2D>(
            "Fase S vs R -- tamano final de la epidemia",
            Tema::colS, "fSR", Tema::colR);

    faseSR->activarSeguimiento(false);
    faseSR->activarAutoescalado(true);
    faseSR->ponerDesvanecido(true);
    faseSR->ponerCabeza(true);
    faseSR->configurarMaxPoints(3000);

    faseSR->agregarSerie("Det", Tema::texto);
    for (int i = 0; i < NUM_STO; ++i)
        faseSR->agregarSerie("SR" + std::to_string(i), paletaMC[i]);


    // =========================================================================
    //  TIEMPO -- S(t), spread Monte Carlo
    // =========================================================================
    dsv::Vista<dsv::GraficaTiempo> tS =
        tablero.add<dsv::GraficaTiempo>(
            "S(t) -- susceptibles, banda Monte Carlo",
            Tema::colS, "tS");

    tS.objeto.configurarVentanaTiempo(150.0f);
    tS.objeto.ponerSombreado(false);

    tS->agregarSerie("Det", Tema::texto);
    for (int i = 0; i < NUM_STO; ++i) {
        sf::Color c = Tema::colS; c.a = 110;
        tS->agregarSerie("S" + std::to_string(i), c);
    }


    // =========================================================================
    //  TIEMPO -- I(t), picos y extinciones
    // =========================================================================
    dsv::Vista<dsv::GraficaTiempo> tI =
        tablero.add<dsv::GraficaTiempo>(
            "I(t) -- infectados: picos y extinciones Monte Carlo",
            Tema::colI, "tI");

    tI.objeto.configurarVentanaTiempo(150.0f);
    tI.objeto.ponerSombreado(true);

    tI->agregarSerie("Det", Tema::texto);
    for (int i = 0; i < NUM_STO; ++i) {
        sf::Color c = paletaMC[i]; c.a = 110;
        tI->agregarSerie("I" + std::to_string(i), c);
    }


    // =========================================================================
    //  TIEMPO -- R(t)
    // =========================================================================
    dsv::Vista<dsv::GraficaTiempo> tR =
        tablero.add<dsv::GraficaTiempo>(
            "R(t) -- recuperados",
            Tema::colR, "tR");

    tR.objeto.configurarVentanaTiempo(150.0f);
    tR.objeto.ponerSombreado(false);

    tR->agregarSerie("Det", Tema::texto);
    for (int i = 0; i < NUM_STO; ++i) {
        sf::Color c = Tema::colR; c.a = 110;
        tR->agregarSerie("R" + std::to_string(i), c);
    }


    // =========================================================================
    //  COMPARATIVA -- I determinista vs media Monte Carlo
    //  Si el ruido solo agrega varianza, ambas curvas coinciden en el pico.
    //  Si la media se desplaza, el ruido cambia el comportamiento promedio.
    // =========================================================================
    dsv::Vista<dsv::GraficaTiempo> cmp =
        tablero.add<dsv::GraficaTiempo>(
            "Comparativa I(t): Det (texto) vs media MC (terracota)",
            Tema::acento, "cmp");

    cmp.objeto.configurarVentanaTiempo(150.0f);
    cmp.objeto.ponerSombreado(false);
    cmp->agregarSerie("Det_I",   Tema::texto);
    cmp->agregarSerie("Media_I", Tema::colI);


    // =========================================================================
    //  PIE CHART -- distribucion actual de la instancia 0
    // =========================================================================
    dsv::Vista<dsv::GraficoCircular> pie =
        tablero.add<dsv::GraficoCircular>(
            "Distribucion [S:I:R] -- instancia MC0", Tema::acento, "pie");
    pie->personalizarColores({Tema::colS, Tema::colI, Tema::colR});

    tablero.setPanelDegradado(Tema::fondoUp, Tema::fondoDown);


    // =========================================================================
    //  PANEL EPIDEMIOLOGICO (izquierda) -- parametros compartidos
    // =========================================================================
    dsv::PanelFlotante PanelEpi(
        window, "Epi",
        dsv::HandleOrientacion::Vertical,
        dsv::DespliegueDir::Der,
        Tema::acento
    );
    PanelEpi.setDegradado(sf::Color(38, 32, 24, 245), sf::Color(24, 20, 15, 245));
    PanelEpi.positionAbsoluta(dsv::Ubicacion::ArribaIzq);

    dsv::MenuFlotante* menuEpi = PanelEpi.crearContenido<dsv::MenuFlotante>(6.f, 14.f);

    dsv::CampoControl& pe_t = menuEpi->agregarFila();
    pe_t.agregar<dsv::CampoTexto>("-- Parametros Epidemiologicos --");

    dsv::CampoControl& pe_sep = menuEpi->agregarFila();
    pe_sep.agregar<dsv::CampoTexto>("(aplican a Det y Sto)");

    dsv::CampoControl& pe_bS = menuEpi->agregarFila();
    pe_bS.agregar<dsv::CampoBarra>("S  Det",
        &instDet.state[SIRdet::S], 0.f, N_TOTAL, Tema::colS);

    dsv::CampoControl& pe_bI = menuEpi->agregarFila();
    pe_bI.agregar<dsv::CampoBarra>("I  Det",
        &instDet.state[SIRdet::I], 0.f, N_TOTAL, Tema::colI);

    dsv::CampoControl& pe_bR = menuEpi->agregarFila();
    pe_bR.agregar<dsv::CampoBarra>("R  Det",
        &instDet.state[SIRdet::R], 0.f, N_TOTAL, Tema::colR);

    dsv::CampoControl& pe_sep2 = menuEpi->agregarFila();
    pe_sep2.agregar<dsv::CampoTexto>("-- Tasas --");

    dsv::CampoControl& pe_beta = menuEpi->agregarFila();
    pe_beta.agregar<dsv::CampoDeslizador>("beta  Transmision",
        &modeloDet.beta, 0.01f, 1.0f);

    dsv::CampoControl& pe_gamma = menuEpi->agregarFila();
    pe_gamma.agregar<dsv::CampoDeslizador>("gamma Recuperacion",
        &modeloDet.gamma, 0.001f, 0.5f);

    dsv::CampoControl& pe_I0 = menuEpi->agregarFila();
    pe_I0.agregar<dsv::CampoDeslizador>("I0  Infectados ini.",
        &I0_ctrl, 1.0f, 100.0f);

    // R0 calculado en vivo
    float R0_display = 0.0f;
    dsv::CampoControl& pe_R0 = menuEpi->agregarFila();
    pe_R0.agregar<dsv::CampoVariable>("R0 = beta/gamma =", &R0_display);

    dsv::CampoControl& pe_res = menuEpi->agregarFila();
    pe_res.agregar<dsv::CampoBoton>("Reset [R]",
        [&]{ initSims(); }, Tema::acento);


    // =========================================================================
    //  PANEL RUIDO (derecha) -- solo modelo estocastico
    // =========================================================================
    dsv::PanelFlotante PanelRuido(
        window, "Ruido",
        dsv::HandleOrientacion::Vertical,
        dsv::DespliegueDir::Izq,
        Tema::colI
    );
    PanelRuido.setDegradado(sf::Color(40, 26, 24, 245), sf::Color(24, 15, 14, 245));
    PanelRuido.positionAbsoluta(dsv::Ubicacion::ArribaDer);

    dsv::MenuFlotante* menuRuido = PanelRuido.crearContenido<dsv::MenuFlotante>(6.f, 14.f);

    dsv::CampoControl& pr_t = menuRuido->agregarFila();
    pr_t.agregar<dsv::CampoTexto>("-- Ruido de Transmision --");

    dsv::CampoControl& pr_sep = menuRuido->agregarFila();
    pr_sep.agregar<dsv::CampoTexto>("(solo modelo estocastico)");

    dsv::CampoControl& pr_s = menuRuido->agregarFila();
    pr_s.agregar<dsv::CampoDeslizador>("sigma  Intensidad",
        &modeloSto.sigma, 0.0f, 0.5f);

    dsv::CampoControl& pr_sep2 = menuRuido->agregarFila();
    pr_sep2.agregar<dsv::CampoTexto>("-- Escenarios --");

    dsv::CampoControl& pr_calm = menuRuido->agregarFila();
    pr_calm.agregar<dsv::CampoBoton>("Sin Ruido (verificar)", [&]{
        modeloSto.sigma = 0.0f;
    }, Tema::acento, Tema::texto, 150.f);

    dsv::CampoControl& pr_mod = menuRuido->agregarFila();
    pr_mod.agregar<dsv::CampoBoton>("Ruido Moderado", [&]{
        modeloSto.sigma = 0.10f;
    }, Tema::colR, Tema::texto, 150.f);

    dsv::CampoControl& pr_sev = menuRuido->agregarFila();
    pr_sev.agregar<dsv::CampoBoton>("Ruido Severo", [&]{
        modeloSto.sigma = 0.40f;
    }, Tema::alerta, Tema::texto, 150.f);

    dsv::CampoControl& pr_sep3 = menuRuido->agregarFila();
    pr_sep3.agregar<dsv::CampoTexto>("-- Brote inicial --");

    // Con pocos infectados iniciales el ruido puede extinguir el brote
    dsv::CampoControl& pr_peq = menuRuido->agregarFila();
    pr_peq.agregar<dsv::CampoBoton>("Brote pequeno (I0=2)", [&]{
        I0_ctrl = 2.0f; initSims();
    }, Tema::colI, Tema::texto, 150.f);

    dsv::CampoControl& pr_gra = menuRuido->agregarFila();
    pr_gra.agregar<dsv::CampoBoton>("Brote grande (I0=50)", [&]{
        I0_ctrl = 50.0f; initSims();
    }, Tema::colS, Tema::texto, 150.f);

    dsv::CampoControl& pr_vs = menuRuido->agregarFila();
    pr_vs.agregar<dsv::CampoVariable>("sigma actual =", &modeloSto.sigma);


    // =========================================================================
    //  PANEL TIEMPO (arriba centro)
    // =========================================================================
    bool  pausa     = true;
    float timeScale = 1.0f;
    sf::Clock fpsClock;
    long long frameCount = 0;
    float fps    = 0.0f;
    float tiempo = 0.0f;

    const sf::Color colorMENU = Tema::textoSec;

    dsv::PanelFlotante PanelTiempo(
        window, "Menu Tiempo",
        dsv::HandleOrientacion::Horizontal,
        dsv::DespliegueDir::Abajo,
        colorMENU
    );
    PanelTiempo.setDegradado(sf::Color(30, 35, 43, 230), sf::Color(21, 24, 29, 230));
    PanelTiempo.positionAbsoluta(dsv::Ubicacion::ArribaCentro);

    dsv::MenuFlotante* menuTiempo = PanelTiempo.crearContenido<dsv::MenuFlotante>(6.f, 12.f);

    dsv::CampoControl& mt_f1 = menuTiempo->agregarFila();
    mt_f1.agregar<dsv::CampoTexto>("-- SIR Determinista vs Estocastico --");

    dsv::CampoControl& mt_f2 = menuTiempo->agregarFila();
    mt_f2.agregar<dsv::CampoVariable>("fps", &fps);
    mt_f2.agregar<dsv::CampoVariable>("t =", &tiempo);

    dsv::CampoControl& mt_f3 = menuTiempo->agregarFila();
    mt_f3.agregar<dsv::CampoBoton>("<<",
        [&]{ timeScale = std::max(0.1f, timeScale - 0.1f); }, colorMENU);
    mt_f3.agregar<dsv::CampoToggleTexto>("", &pausa, "Pausa", "Play", colorMENU);
    mt_f3.agregar<dsv::CampoBoton>(">>", [&]{ timeScale += 0.1f; }, colorMENU);

    dsv::CampoControl& mt_f4 = menuTiempo->agregarFila();
    mt_f4.agregar<dsv::CampoVariable>("Speed x", &timeScale);

    dsv::CampoControl& mt_f5 = menuTiempo->agregarFila();
    mt_f5.agregar<dsv::CampoBoton>("Reset Vel", [&]{ timeScale = 1.0f; });
    mt_f5.agregar<dsv::CampoToggle>("Pausa", &pausa, colorMENU);

    dsv::CampoControl& mt_f6 = menuTiempo->agregarFila();
    mt_f6.agregar<dsv::CampoBoton>("Reset [R]",
        [&]{ initSims(); tiempo = 0.0f; }, colorMENU);


    // =========================================================================
    //  BUCLE PRINCIPAL
    // =========================================================================
    sf::Clock clock;
    sf::Time  accumulator = sf::Time::Zero;
    // ups = 0.01f: el SIR evoluciona en escala de dias.
    // Determinista: RK4_step. Estocastico: sim::step detecta noise_dim=1
    // y llama EM_step_simple (Euler-Maruyama).
    sf::Time  ups = sf::seconds(0.01f);

    while (window.isOpen()) {

        // --- Eventos ----------------------------------------------------------
        sf::Event event;
        while (window.pollEvent(event)) {
            if (event.type == sf::Event::Closed) window.close();
            PanelTiempo.gestionarEvento(event);
            PanelEpi.gestionarEvento(event);
            PanelRuido.gestionarEvento(event);
            fase3D->gestionarEvento(event, window);

            if (event.type == sf::Event::KeyPressed) {
                if (event.key.code == sf::Keyboard::Space)
                    pausa = !pausa;
                if (event.key.code == sf::Keyboard::Up)
                    timeScale += 0.2f;
                if (event.key.code == sf::Keyboard::Down)
                    timeScale = std::max(0.1f, timeScale - 0.2f);
                if (event.key.code == sf::Keyboard::R) {
                    initSims(); tiempo = 0.0f;
                }
            }
        }

        // --- Sincronizar parametros epidemiologicos al estocastico ------------
        modeloSto.beta  = modeloDet.beta;
        modeloSto.gamma = modeloDet.gamma;

        R0_display = (modeloDet.gamma > 0.0f) ? modeloDet.beta / modeloDet.gamma : 0.0f;

        // --- Simulacion -------------------------------------------------------
        sf::Time elapsed = clock.restart();
        if (!pausa)
            accumulator += elapsed * timeScale;

        while (accumulator >= ups) {
            float dt = ups.asSeconds();

            dsv::sim::RK4_step(instDet, dt);

            for (auto& s : simsSto) {
                dsv::sim::step(s, dt);
                // El ruido puede dejar un compartimento ligeramente por debajo de 0
                for (size_t k = 0; k < SIRsto::dim; ++k)
                    s.state[k] = std::max(0.0f, s.state[k]);
            }

            tiempo = instDet.t;
            accumulator -= ups;
        }

        // --- Alimentar graficas -----------------------------------------------
        if (!pausa) {
            const float tDet = instDet.t;
            const float Sd   = instDet.state[SIRdet::S];
            const float Id   = instDet.state[SIRdet::I];
            const float Rd   = instDet.state[SIRdet::R];

            // Determinista
            fase3D.objeto.getGestor().push_back({Sd, Id, Rd}, "Det");
            faseSI->push_back(Sd, Id, "Det");
            faseSR->push_back(Sd, Rd, "Det");
            tS->push_back(Sd, tDet, "Det");
            tI->push_back(Id, tDet, "Det");
            tR->push_back(Rd, tDet, "Det");
            cmp->push_back(Id, tDet, "Det_I");

            // Monte Carlo
            float sumI = 0.0f;
            for (int i = 0; i < NUM_STO; ++i) {
                const std::string si = std::to_string(i);
                const float S = simsSto[i].state[SIRsto::S];
                const float I = simsSto[i].state[SIRsto::I];
                const float R = simsSto[i].state[SIRsto::R];
                const float t = simsSto[i].t;

                sumI += I;

                fase3D.objeto.getGestor().push_back({S, I, R}, "MC" + si);
                faseSI->push_back(S, I, "SI" + si);
                faseSR->push_back(S, R, "SR" + si);

                tS->push_back(S, t, "S" + si);
                tI->push_back(I, t, "I" + si);
                tR->push_back(R, t, "R" + si);
            }

            // Media Monte Carlo para la comparativa
            cmp->push_back(sumI / NUM_STO, tDet, "Media_I");

            // Distribucion de la instancia 0
            pie->push_back({
                simsSto[0].state[SIRsto::S],
                simsSto[0].state[SIRsto::I],
                simsSto[0].state[SIRsto::R]
            });
        }

        // --- FPS --------------------------------------------------------------
        frameCount++;
        if (fpsClock.getElapsedTime().asSeconds() >= 1.0f) {
            fps        = static_cast<float>(frameCount);
            frameCount = 0;
            fpsClock.restart();
        }

        // --- Renderizado ------------------------------------------------------
        tablero.draw();
        PanelTiempo.draw();
        PanelEpi.draw();
        PanelRuido.draw();
        window.display();
    }

    return 0;
}