#include "PluginEditor.h"

#include <functional>

using juce::Colour;
using motor::numPistas;

namespace
{
constexpr int ancho = 1200, alto = 590;
constexpr int rejillaX = 176, rejillaY = 104, rejillaAncho = 812, filaAlto = 53;

namespace color
{
const Colour fondo { 0xff12131a }, panel { 0xff1b1d27 }, hueco { 0xff242734 }, huecoClaro { 0xff2d3141 };
const Colour borde { 0xff363b4d }, texto { 0xffeceef5 }, tenue { 0xff8d94ab }, acento { 0xffffb547 };

const Colour pistas[numPistas] = { Colour { 0xffff6b5e }, Colour { 0xffffa14a }, Colour { 0xffffd75a },
                                   Colour { 0xff7ee081 }, Colour { 0xff45d6c0 }, Colour { 0xff56b4ff },
                                   Colour { 0xff9b8cff }, Colour { 0xfff27fd0 } };
}

juce::Font letra (float tamano, bool negrita = false)
{
    return juce::Font (juce::FontOptions ("Segoe UI", tamano, negrita ? juce::Font::bold : juce::Font::plain));
}

class Estilo final : public juce::LookAndFeel_V4
{
public:
    Estilo()
    {
        setColour (juce::PopupMenu::backgroundColourId, color::panel);
        setColour (juce::PopupMenu::textColourId, color::texto);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, color::huecoClaro);
        setColour (juce::PopupMenu::highlightedTextColourId, color::acento);
        setColour (juce::ComboBox::textColourId, color::texto);
        setColour (juce::Label::textColourId, color::texto);
        setColour (juce::TextButton::buttonColourId, color::hueco);
        setColour (juce::TextButton::buttonOnColourId, color::acento);
        setColour (juce::TextButton::textColourOffId, color::texto);
        setColour (juce::TextButton::textColourOnId, color::fondo);
        setColour (juce::Slider::rotarySliderFillColourId, color::acento);
        setColour (juce::Slider::trackColourId, color::acento);
        setColour (juce::Slider::backgroundColourId, color::huecoClaro);
        setColour (juce::Slider::thumbColourId, color::texto);
        setColour (juce::Slider::textBoxTextColourId, color::texto);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::TextEditor::backgroundColourId, color::huecoClaro);
        setColour (juce::TextEditor::textColourId, color::texto);
        setColour (juce::BubbleComponent::backgroundColourId, color::huecoClaro);
        setColour (juce::BubbleComponent::outlineColourId, color::borde);
        setColour (juce::TooltipWindow::textColourId, color::texto);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int altoBoton) override
    {
        return letra (juce::jmin (15.0f, (float) altoBoton * 0.55f), true);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override   { return letra (14.0f); }
    juce::Font getPopupMenuFont() override                  { return letra (15.0f); }

    void drawButtonBackground (juce::Graphics& g, juce::Button& boton, const Colour& base, bool encima, bool abajo) override
    {
        const auto area = boton.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (abajo ? base.darker (0.15f) : encima ? base.brighter (0.12f) : base);
        g.fillRoundedRectangle (area, 6.0f);
        g.setColour (boton.getToggleState() ? base.brighter (0.3f) : color::borde);
        g.drawRoundedRectangle (area, 6.0f, 1.0f);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& caja) override
    {
        const auto area = juce::Rectangle<float> (0.5f, 0.5f, (float) w - 1.0f, (float) h - 1.0f);
        g.setColour (caja.isMouseOver (true) ? color::huecoClaro : color::hueco);
        g.fillRoundedRectangle (area, 6.0f);
        g.setColour (color::borde);
        g.drawRoundedRectangle (area, 6.0f, 1.0f);

        juce::Path flecha;
        const float x = (float) w - 15.0f, y = (float) h * 0.5f;
        flecha.addTriangle (x - 4.0f, y - 2.0f, x + 4.0f, y - 2.0f, x, y + 3.0f);
        g.setColour (color::tenue);
        g.fillPath (flecha);
    }

    void positionComboBoxText (juce::ComboBox& caja, juce::Label& etiqueta) override
    {
        etiqueta.setBounds (6, 0, caja.getWidth() - 28, caja.getHeight());
        etiqueta.setFont (getComboBoxFont (caja));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float lugar,
                           float desde, float hasta, juce::Slider& perilla) override
    {
        const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
        const float radio = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 3.0f;
        const auto centro = area.getCentre();
        const float angulo = desde + lugar * (hasta - desde);
        const auto relleno = perilla.findColour (juce::Slider::rotarySliderFillColourId);

        juce::Path riel, valor;
        riel.addCentredArc (centro.x, centro.y, radio, radio, 0.0f, desde, hasta, true);
        valor.addCentredArc (centro.x, centro.y, radio, radio, 0.0f, desde, angulo, true);
        const juce::PathStrokeType trazo (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (color::huecoClaro);
        g.strokePath (riel, trazo);

        if (lugar > 0.001f)
        {
            g.setColour (relleno);
            g.strokePath (valor, trazo);
        }

        g.setColour (color::hueco.brighter (perilla.isMouseOverOrDragging() ? 0.15f : 0.05f));
        g.fillEllipse (juce::Rectangle<float> (radio * 1.4f, radio * 1.4f).withCentre (centro));
        g.setColour (color::texto);
        g.setFont (letra (juce::jmax (10.0f, radio * 0.68f), true));
        g.drawText (juce::String (juce::roundToInt (perilla.getValue())), area, juce::Justification::centred);
    }
};

// Un candado dibujado: cerrado y de color, o abierto y gris.
struct BotonCandado final : juce::Button
{
    BotonCandado() : juce::Button ("candado") { setClickingTogglesState (true); }

    void paintButton (juce::Graphics& g, bool encima, bool) override
    {
        const bool cerrado = getToggleState();
        const auto centro = getLocalBounds().toFloat().getCentre();
        const float x = centro.x, y = centro.y + 3.5f;

        juce::Path arco;
        const float giro = juce::MathConstants<float>::halfPi;
        arco.addCentredArc (x, y - 6.0f, 3.8f, 4.0f, 0.0f, -giro, giro, true);
        arco.startNewSubPath (x - 3.8f, y - 6.0f);
        arco.lineTo (x - 3.8f, y - 3.0f);

        if (cerrado)
        {
            arco.startNewSubPath (x + 3.8f, y - 6.0f);
            arco.lineTo (x + 3.8f, y - 3.0f);
        }

        g.setColour (cerrado ? color::acento : encima ? color::texto : color::tenue.withAlpha (0.7f));
        g.strokePath (arco, juce::PathStrokeType (1.8f));
        g.fillRoundedRectangle (x - 6.0f, y - 3.5f, 12.0f, 9.0f, 2.0f);
    }
};

// Botón que además avisa del clic derecho.
struct BotonConMenu final : juce::TextButton
{
    std::function<void()> alClicDerecho;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && alClicDerecho != nullptr)
            alClicDerecho();
        else
            juce::TextButton::mouseDown (e);
    }
};

struct NombreDePista final : juce::Label
{
    std::function<void()> alClicDerecho;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && alClicDerecho != nullptr)
            alClicDerecho();
        else
            juce::Label::mouseDown (e);
    }
};

//==============================================================================
// Fuerza, probabilidad y redoble de un paso.
class PanelDePaso final : public juce::Component
{
public:
    explicit PanelDePaso (OchoProcessor& o) : ocho (o)
    {
        for (auto* s : { &fuerza, &probabilidad })
        {
            s->setSliderStyle (juce::Slider::LinearHorizontal);
            s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 22);
            s->setRange (0.0, 100.0, 1.0);
            s->onValueChange = [this] { guardar(); };
            s->onDragEnd = [this] { ocho.avisarCambio(); };
            addAndMakeVisible (s);
        }

        redoble.addItemList ({ "Un golpe", "Redoble de 2", "Tresillo (3 golpes en 2 pasos)" }, 1);
        redoble.onChange = [this] { guardar(); ocho.avisarCambio(); };
        cerrar.setButtonText ("Listo");
        cerrar.onClick = [this] { setVisible (false); };
        addAndMakeVisible (redoble);
        addAndMakeVisible (cerrar);
        setSize (300, 176);
    }

    void abrir (int nuevaPista, int nuevoPaso)
    {
        pista = nuevaPista;
        paso = nuevoPaso;
        patron = ocho.numPatronEnPantalla();
        const auto p = ocho.patrones[(size_t) patron].leer (pista, paso);
        fuerza.setValue (p.fuerza, juce::dontSendNotification);
        probabilidad.setValue (p.probabilidad, juce::dontSendNotification);
        redoble.setSelectedId ((int) p.redoble + 1, juce::dontSendNotification);
        fuerza.setColour (juce::Slider::trackColourId, color::pistas[pista]);
        probabilidad.setColour (juce::Slider::trackColourId, color::pistas[pista]);
        setVisible (true);
        toFront (false);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (color::panel);
        g.fillRoundedRectangle (area, 10.0f);
        g.setColour (color::pistas[pista]);
        g.drawRoundedRectangle (area, 10.0f, 1.5f);
        g.setFont (letra (15.0f, true));
        g.drawText (ocho.nombreDePista (pista) + ", paso " + juce::String (paso + 1), 14, 8, 200, 24,
                    juce::Justification::centredLeft);
        g.setColour (color::tenue);
        g.setFont (letra (13.0f));
        g.drawText ("Fuerza", 14, 40, 84, 24, juce::Justification::centredLeft);
        g.drawText ("Probabilidad", 14, 70, 84, 24, juce::Justification::centredLeft);
        g.drawText ("Golpes", 14, 102, 84, 26, juce::Justification::centredLeft);
    }

    void resized() override
    {
        fuerza.setBounds (92, 40, 200, 24);
        probabilidad.setBounds (92, 70, 200, 24);
        redoble.setBounds (96, 102, 190, 26);
        cerrar.setBounds (206, 138, 80, 26);
    }

private:
    void guardar()
    {
        ocho.patrones[(size_t) patron].escribir (pista, paso, { true, (int) fuerza.getValue(), (int) probabilidad.getValue(),
                                                               (motor::Redoble) (redoble.getSelectedId() - 1) });
        ++ocho.cambios;
    }

    OchoProcessor& ocho;
    juce::Slider fuerza, probabilidad;
    juce::ComboBox redoble;
    juce::TextButton cerrar;
    int pista = 0, paso = 0, patron = 0;
};

//==============================================================================
class PanelDeGuardar final : public juce::Component
{
public:
    PanelDeGuardar()
    {
        nombre.setFont (letra (15.0f));
        nombre.setInputRestrictions (60);
        nombre.setColour (juce::TextEditor::backgroundColourId, color::hueco);
        nombre.setColour (juce::TextEditor::textColourId, color::texto);
        nombre.setColour (juce::TextEditor::outlineColourId, color::borde);
        nombre.setColour (juce::TextEditor::focusedOutlineColourId, color::acento);
        nombre.onReturnKey = [this] { aceptar(); };
        nombre.onEscapeKey = [this] { setVisible (false); };
        guardar.setButtonText ("Guardar");
        guardar.onClick = [this] { aceptar(); };
        cancelar.setButtonText ("Cancelar");
        cancelar.onClick = [this] { setVisible (false); };
        addAndMakeVisible (nombre);
        addAndMakeVisible (guardar);
        addAndMakeVisible (cancelar);
        setSize (320, 126);
    }

    std::function<void (const juce::String&)> alGuardar;

    void abrir (const juce::String& sugerido)
    {
        nombre.setText (sugerido, false);
        setVisible (true);
        toFront (false);

        if (isShowing())
            nombre.grabKeyboardFocus();

        nombre.selectAll();
    }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (color::panel);
        g.fillRoundedRectangle (area, 10.0f);
        g.setColour (color::acento);
        g.drawRoundedRectangle (area, 10.0f, 1.5f);
        g.setFont (letra (15.0f, true));
        g.drawText (txt ("Guardar en la biblioteca"), 14, 8, 290, 24, juce::Justification::centredLeft);
    }

    void resized() override
    {
        nombre.setBounds (14, 40, 292, 30);
        cancelar.setBounds (128, 84, 84, 28);
        guardar.setBounds (222, 84, 84, 28);
    }

private:
    void aceptar()
    {
        if (nombre.getText().trim().isEmpty())
            return;

        setVisible (false);

        if (alGuardar != nullptr)
            alGuardar (nombre.getText());
    }

    juce::TextEditor nombre;
    juce::TextButton guardar, cancelar;
};

//==============================================================================
class Cuadricula final : public juce::Component
{
public:
    explicit Cuadricula (OchoProcessor& o) : ocho (o) {}

    std::function<void (int, int, juce::Rectangle<int>)> alClicDerecho;
    std::function<void()> alTocar;
    bool estaPintando() const   { return pintando; }
    int pagina = 0;         // solo con 4 compases: 0 = 1 y 2, 1 = 3 y 4

    int pasosVisibles() const   { return juce::jmin (32, ocho.patronEnPantalla().numPasos.load()); }
    int primerPaso() const      { return ocho.patronEnPantalla().numPasos > 32 ? pagina * 32 : 0; }

    void paint (juce::Graphics& g) override
    {
        const auto& patron = ocho.patronEnPantalla();
        const int visibles = pasosVisibles(), primero = primerPaso();
        const int sonando = ocho.patronSonando == ocho.numPatronEnPantalla() ? ocho.pasoActual.load() - primero : -1;

        for (int columna = 0; columna < visibles; ++columna)
        {
            if (columna == sonando)
            {
                g.setColour (color::texto.withAlpha (0.10f));
                g.fillRoundedRectangle (celda (0, columna).getUnion (celda (numPistas - 1, columna)).expanded (1.0f), 5.0f);
            }

            for (int pista = 0; pista < numPistas; ++pista)
                pintarPaso (g, patron.leer (pista, primero + columna), pista, columna, columna == sonando);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (alTocar != nullptr)
            alTocar();

        pintando = false;
        int pista = 0, columna = 0;

        if (! encontrar (e.getPosition(), pista, columna))
            return;

        const int paso = primerPaso() + columna;
        auto valor = ocho.patronEnPantalla().leer (pista, paso);

        if (e.mods.isPopupMenu())
        {
            if (! valor.prendido)
            {
                poner (pista, paso, true);
                ocho.avisarCambio();
            }

            if (alClicDerecho != nullptr)
                alClicDerecho (pista, paso, celda (pista, columna).toNearestInt());

            return;
        }

        pintando = true;
        prender = ! valor.prendido;
        ultimaPista = pista;
        ultimaColumna = columna;
        poner (pista, paso, prender);
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        int pista = 0, columna = 0;

        if (! pintando || ! encontrar (e.getPosition(), pista, columna))
            return;

        // Rellena lo que el mouse se haya saltado si se mueve rápido.
        const int saltos = juce::jmax (1, std::abs (columna - ultimaColumna), std::abs (pista - ultimaPista));

        for (int i = 1; i <= saltos; ++i)
            poner (ultimaPista + (pista - ultimaPista) * i / saltos,
                   primerPaso() + ultimaColumna + (columna - ultimaColumna) * i / saltos, prender);

        ultimaPista = pista;
        ultimaColumna = columna;
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (pintando)
            ocho.avisarCambio();

        pintando = false;
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& rueda) override
    {
        int pista = 0, columna = 0;

        if (rueda.deltaY == 0.0f || ! encontrar (e.getPosition(), pista, columna))
            return;

        auto& patron = ocho.patronEnPantalla();
        auto paso = patron.leer (pista, primerPaso() + columna);

        if (paso.prendido)
        {
            paso.fuerza = juce::jlimit (5, 100, paso.fuerza + (rueda.deltaY > 0.0f ? 5 : -5));
            patron.escribir (pista, primerPaso() + columna, paso);
            ocho.avisarCambio();
            repaint();
        }
    }

private:
    juce::Rectangle<float> celda (int pista, int columna) const
    {
        const float w = (float) getWidth() / (float) pasosVisibles();
        return juce::Rectangle<float> ((float) columna * w, (float) (pista * filaAlto), w, (float) filaAlto).reduced (2.0f, 6.0f);
    }

    bool encontrar (juce::Point<int> donde, int& pista, int& columna) const
    {
        if (! getLocalBounds().contains (donde))
            return false;

        pista = juce::jlimit (0, numPistas - 1, donde.y / filaAlto);
        columna = juce::jlimit (0, pasosVisibles() - 1, donde.x * pasosVisibles() / getWidth());
        return true;
    }

    void poner (int pista, int paso, bool prendido)
    {
        auto& patron = ocho.patronEnPantalla();

        if (patron.leer (pista, paso).prendido != prendido)
        {
            motor::Paso nuevo;
            nuevo.prendido = prendido;
            patron.escribir (pista, paso, nuevo);
        }
    }

    void pintarPaso (juce::Graphics& g, const motor::Paso& paso, int pista, int columna, bool suena) const
    {
        const auto area = celda (pista, columna);
        const auto tono = color::pistas[pista];
        g.setColour ((columna / 4) % 2 == 0 ? color::huecoClaro : color::hueco);
        g.fillRoundedRectangle (area, 4.0f);

        if (! paso.prendido)
            return;

        // El color sube con la fuerza; la probabilidad lo deslava.
        const float fuerza = (float) paso.fuerza / 100.0f;
        const float solidez = 0.45f + 0.55f * (float) paso.probabilidad / 100.0f;
        g.setColour (tono.withAlpha (0.22f));
        g.fillRoundedRectangle (area, 4.0f);

        const int golpes = paso.redoble == motor::Redoble::tresillo ? 3 : paso.redoble == motor::Redoble::doble ? 2 : 1;
        const auto lleno = area.withTop (area.getBottom() - area.getHeight() * juce::jmax (0.12f, fuerza));
        const float w = lleno.getWidth() / (float) golpes;
        g.setGradientFill (juce::ColourGradient (tono.brighter (suena ? 0.9f : 0.25f).withAlpha (solidez), 0.0f, lleno.getY(),
                                                 tono.brighter (suena ? 0.5f : 0.0f).withAlpha (solidez), 0.0f, lleno.getBottom(), false));

        for (int i = 0; i < golpes; ++i)
            g.fillRoundedRectangle (lleno.withX (lleno.getX() + w * (float) i).withWidth (golpes > 1 ? w - 1.5f : w),
                                    golpes > 1 ? 2.0f : 4.0f);

        if (suena)
        {
            g.setColour (juce::Colours::white);
            g.drawRoundedRectangle (area, 4.0f, 1.5f);
        }

        if (paso.probabilidad < 100)
        {
            const auto etiqueta = area.withHeight (13.0f);
            g.setColour (color::fondo.withAlpha (0.8f));
            g.fillRoundedRectangle (etiqueta, 3.0f);
            g.setColour (color::texto);
            g.setFont (letra (10.0f, true));
            g.drawText (juce::String (paso.probabilidad), etiqueta, juce::Justification::centred);
        }
    }

    OchoProcessor& ocho;
    bool pintando = false, prender = true;
    int ultimaPista = 0, ultimaColumna = 0;
};
}

//==============================================================================
class Interfaz final : public juce::Component,
                       private juce::Timer
{
    using Estado = juce::AudioProcessorValueTreeState;

public:
    explicit Interfaz (OchoProcessor& o)
        : ocho (o), cuadricula (o), panel (o),
          enlacePatron (*o.parametros.getParameter ("patron"), [this] (float) { dejarDeSeguir(); }),
          enlaceModo (*o.parametros.getParameter ("modo"), [this] (float) { dejarDeSeguir(); })
    {
        setLookAndFeel (&estilo);

        for (int i = 0; i < OchoProcessor::numPatrones; ++i)
        {
            auto& boton = patrones[(size_t) i];
            boton.setButtonText (juce::String::charToString ((juce::juce_wchar) ('A' + i)));
            boton.setTooltip (txt ("Clic derecho: copiar, pegar o limpiar"));
            boton.onClick = [this, i] { verPatron (i); };
            boton.alClicDerecho = [this, i] { verPatron (i); menuDePatron (i); };
            addAndMakeVisible (boton);
        }

        for (int i = 0; i < 3; ++i)
        {
            auto& boton = compases[(size_t) i];
            boton.setButtonText (juce::String (1 << i));
            boton.onClick = [this, i] { ocho.patronEnPantalla().numPasos = 16 << i; cuadricula.pagina = 0; ocho.avisarCambio(); };
            addAndMakeVisible (boton);
        }

        for (int i = 0; i < 2; ++i)
        {
            auto& boton = paginas[(size_t) i];
            boton.setButtonText (i == 0 ? "1-2" : "3-4");
            boton.setTooltip (txt ("Compases que se ven"));
            boton.onClick = [this, i] { cuadricula.pagina = i; ponerAlDia(); };
            addChildComponent (boton);
        }

        genero.setTooltip (txt ("Género: carga su ritmo base y guía a Nuevo ritmo"));
        genero.onClick = [this] { menuDeGeneros(); };
        addAndMakeVisible (genero);

        nuevo.setButtonText ("Nuevo ritmo");
        nuevo.setTooltip (txt ("Inventa otro ritmo del género escogido"));
        nuevo.setColour (juce::TextButton::buttonColourId, Colour { 0xff7c5cff });
        nuevo.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        nuevo.onClick = [this]
        {
            panel.setVisible (false);
            decir (ocho.nuevoRitmo (juce::Random::getSystemRandom()));
            ponerAlDia();
        };
        addAndMakeVisible (nuevo);

        fill.setButtonText ("FILL");
        fill.setTooltip (txt ("Redoble al final del compás"));
        fill.onClick = [this] { ocho.pedirFill = true; };
        addAndMakeVisible (fill);

        borrar.setButtonText ("Borrar todo");
        borrar.setTooltip (txt ("Vacía la cuadrícula del patrón en pantalla"));
        borrar.onClick = [this]
        {
            panel.setVisible (false);
            ocho.limpiarPatron();
            ponerAlDia();
        };
        addAndMakeVisible (borrar);

        deshacer.setButtonText ("Deshacer");
        deshacer.setTooltip (txt ("Regresa lo último que se borró o reemplazó"));
        deshacer.onClick = [this]
        {
            panel.setVisible (false);
            ocho.deshacer();
            mensaje.clear();        // hablaba de lo que se acaba de quitar
            ponerAlDia();
        };
        addAndMakeVisible (deshacer);

        biblioteca.setButtonText ("Biblioteca");
        biblioteca.setTooltip (txt ("Guarda este patrón o carga uno que ya guardaste"));
        biblioteca.onClick = [this] { menuDeBiblioteca(); };
        addAndMakeVisible (biblioteca);

        perilla (humano, "humano", enlaceHumano, color::acento);
        humano.setTooltip (txt ("Mueve un poco el tiempo y la fuerza de cada golpe"));

        modo[0].setButtonText ("Libre");
        modo[1].setButtonText (txt ("Canción"));
        modo[0].setTooltip (txt ("Con Play suena el patrón que está en pantalla"));
        modo[1].setTooltip (txt ("Las notas del piano roll escogen el patrón: C5 toca el A, C#5 el B... La cuadrícula sigue al que suena"));

        for (int i = 0; i < 2; ++i)
        {
            modo[(size_t) i].onClick = [this, i]
            {
                // En Libre suena el que está en pantalla: que no brinque a otro.
                if (i == OchoProcessor::libre)
                    verPatron (ocho.numPatronEnPantalla());

                enlaceModo.setValueAsCompleteGesture ((float) i);
            };
            addAndMakeVisible (modo[(size_t) i]);
        }

        for (int i = 0; i < numPistas; ++i)
        {
            auto& fila = filas[(size_t) i];
            fila.nombre.setFont (letra (15.0f, true));
            fila.nombre.setEditable (false, true, false);
            fila.nombre.setTooltip (txt ("Doble clic: cambiar nombre. Clic derecho: tipo y nota"));
            fila.nombre.onTextChange = [this, i] { ocho.cambiarNombre (i, filas[(size_t) i].nombre.getText()); };
            fila.nombre.alClicDerecho = [this, i] { menuDePista (i); };
            addAndMakeVisible (fila.nombre);

            fila.candado.setComponentID ("candado" + juce::String (i + 1));
            fila.candado.setTooltip (txt ("Candado: Nuevo ritmo y el género no tocan esta pista"));
            fila.candado.onClick = [this, i] { ocho.cerrarPista (i, filas[(size_t) i].candado.getToggleState()); };
            addAndMakeVisible (fila.candado);

            fila.mute.setButtonText ("M");
            fila.mute.setClickingTogglesState (true);
            fila.mute.setColour (juce::TextButton::buttonOnColourId, Colour { 0xffff5c5c });
            fila.mute.setTooltip ("Silenciar la pista");
            fila.enlaceMute = std::make_unique<Estado::ButtonAttachment> (ocho.parametros, OchoProcessor::id ("mute", i), fila.mute);
            addAndMakeVisible (fila.mute);

            perilla (fila.swing, OchoProcessor::id ("swing", i), fila.enlaceSwing, color::pistas[i]);
            fila.swing.setTooltip ("Swing: atrasa los pasos de en medio");

            fila.dinamica.addItemList (OchoProcessor::nombresDeDinamicas(), 1);
            fila.dinamica.setTooltip (txt ("Cómo varía la fuerza sola"));
            fila.enlaceDinamica = std::make_unique<Estado::ComboBoxAttachment> (ocho.parametros, OchoProcessor::id ("dinamica", i), fila.dinamica);
            addAndMakeVisible (fila.dinamica);
        }

        cuadricula.alTocar = [this] { panel.setVisible (false); guardarPatron.setVisible (false); };
        cuadricula.alClicDerecho = [this] (int pista, int paso, juce::Rectangle<int> celda)
        {
            celda += cuadricula.getPosition();
            const int y = celda.getBottom() + panel.getHeight() + 6 < alto ? celda.getBottom() + 4
                                                                             : celda.getY() - panel.getHeight() - 4;
            panel.setTopLeftPosition (juce::jlimit (8, ancho - panel.getWidth() - 8, celda.getCentreX() - panel.getWidth() / 2), y);
            panel.abrir (pista, paso);
        };
        addAndMakeVisible (cuadricula);
        addChildComponent (panel);
        addChildComponent (guardarPatron);
        guardarPatron.alGuardar = [this] (const juce::String& nombre) { decir (ocho.guardarEnBiblioteca (nombre)); };

        setSize (ancho, alto);
        ponerAlDia();
        startTimerHz (30);
    }

    ~Interfaz() override
    {
        stopTimer();
        setLookAndFeel (nullptr);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (color::fondo);
        g.setGradientFill (juce::ColourGradient (color::panel.brighter (0.06f), 0.0f, 0.0f, color::panel, 0.0f, 70.0f, false));
        g.fillRect (0, 0, ancho, 70);
        g.setColour (color::borde.withAlpha (0.6f));
        g.fillRect (0, 70, ancho, 1);

        // El nombre completo no cabe en una línea.
        g.setColour (color::tenue);
        g.setFont (letra (12.0f, true));
        g.drawText ("ULTIMATE OMNI", 19, 7, 122, 14, juce::Justification::centredLeft);
        g.setColour (color::texto);
        g.setFont (letra (20.0f, true));
        g.drawText ("Drum Design", 18, 20, 124, 24, juce::Justification::centredLeft);
        for (int i = 0; i < numPistas; ++i)
        {
            g.setColour (color::pistas[i]);
            g.fillRoundedRectangle (20.0f + 11.0f * (float) i, 49.0f, 8.0f, 5.0f, 2.0f);
        }

        g.setColour (color::tenue);
        g.setFont (letra (11.0f, true));
        titulo (g, txt ("PATRÓN"), 146, 316);
        titulo (g, "COMPASES", 480, 108);
        titulo (g, txt ("GÉNERO"), 606, 116);
        titulo (g, "HUMANO", 908, 70);
        titulo (g, "MODO", 1000, 184);
        g.drawText ("SWING", 996, 82, 60, 18, juce::Justification::centred);
        g.drawText (txt ("DINÁMICA"), 1066, 82, 118, 18, juce::Justification::centred);

        const int visibles = cuadricula.pasosVisibles();
        const float w = (float) rejillaAncho / (float) visibles;

        for (int i = 0; i < visibles; i += 4)
        {
            const int paso = cuadricula.primerPaso() + i;
            g.setColour (i % 16 == 0 ? color::acento : color::tenue);
            g.drawText (juce::String (paso / 16 + 1) + "." + juce::String (paso % 16 / 4 + 1),
                        rejillaX + juce::roundToInt ((float) i * w) + 4, 82, 40, 18, juce::Justification::centredLeft);
        }

        for (int i = 0; i < numPistas; ++i)
        {
            const auto fila = juce::Rectangle<int> (12, rejillaY + i * filaAlto + 3, ancho - 24, filaAlto - 6).toFloat();
            g.setColour (color::panel);
            g.fillRoundedRectangle (fila, 8.0f);
            g.setColour (color::pistas[i]);
            g.fillRoundedRectangle (fila.withWidth (5.0f), 2.5f);
        }

        g.setColour (mensaje.isEmpty() ? color::tenue : color::acento);
        g.setFont (letra (14.0f));
        g.drawText (mensaje.isEmpty() ? txt ("Clic: prende o apaga.   Arrastrar: pinta.   Rueda: fuerza.   Clic derecho: fuerza, probabilidad y redoble.")
                                      : mensaje,
                    18, rejillaY + numPistas * filaAlto + 12, 772, 30, juce::Justification::centredLeft);
    }

    void resized() override
    {
        for (int i = 0; i < OchoProcessor::numPatrones; ++i)
            patrones[(size_t) i].setBounds (146 + i * 40, 26, 36, 34);

        for (int i = 0; i < 3; ++i)
            compases[(size_t) i].setBounds (480 + i * 37, 26, 34, 34);

        genero.setBounds (606, 26, 116, 34);
        nuevo.setBounds (730, 26, 108, 34);
        fill.setBounds (846, 26, 62, 34);
        humano.setBounds (920, 22, 46, 46);
        biblioteca.setBounds (806, rejillaY + numPistas * filaAlto + 12, 118, 30);
        guardarPatron.setTopLeftPosition (806 + 118 - guardarPatron.getWidth(), rejillaY + numPistas * filaAlto + 6 - guardarPatron.getHeight());
        deshacer.setBounds (936, rejillaY + numPistas * filaAlto + 12, 118, 30);
        borrar.setBounds (1066, rejillaY + numPistas * filaAlto + 12, 118, 30);
        modo[0].setBounds (1000, 26, 88, 34);
        modo[1].setBounds (1094, 26, 90, 34);
        paginas[0].setBounds (24, 80, 62, 22);
        paginas[1].setBounds (92, 80, 62, 22);

        for (int i = 0; i < numPistas; ++i)
        {
            auto& fila = filas[(size_t) i];
            const int y = rejillaY + i * filaAlto;
            fila.nombre.setBounds (22, y + 12, 92, 29);
            fila.candado.setBounds (114, y + 14, 24, 25);
            fila.mute.setBounds (138, y + 14, 28, 25);
            fila.swing.setBounds (1004, y + 5, 43, 43);
            fila.dinamica.setBounds (1066, y + 13, 118, 27);
        }

        cuadricula.setBounds (rejillaX, rejillaY, rejillaAncho, numPistas * filaAlto);
    }

private:
    struct Fila
    {
        NombreDePista nombre;
        BotonCandado candado;
        juce::TextButton mute;
        juce::Slider swing;
        juce::ComboBox dinamica;
        std::unique_ptr<Estado::ButtonAttachment> enlaceMute;
        std::unique_ptr<Estado::SliderAttachment> enlaceSwing;
        std::unique_ptr<Estado::ComboBoxAttachment> enlaceDinamica;
    };

    static void titulo (juce::Graphics& g, const juce::String& t, int x, int w)
    {
        g.drawText (t, x, 7, w, 16, juce::Justification::centred);
    }

    void perilla (juce::Slider& s, const juce::String& idParametro, std::unique_ptr<Estado::SliderAttachment>& enlace, Colour tono)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setColour (juce::Slider::rotarySliderFillColourId, tono);
        enlace = std::make_unique<Estado::SliderAttachment> (ocho.parametros, idParametro, s);
        s.setDoubleClickReturnValue (true, 0.0);
        addAndMakeVisible (s);
    }

    void timerCallback() override
    {
        seguirLaRola();
        const int cambios = ocho.cambios, paso = ocho.pasoActual, sonando = ocho.patronSonando;

        if (cambios != cambiosVistos || sonando != sonandoVisto)
        {
            cambiosVistos = cambios;
            sonandoVisto = sonando;
            ponerAlDia();
        }

        if (paso != pasoVisto)
        {
            pasoVisto = paso;
            cuadricula.repaint();
        }

        fill.setToggleState (ocho.pedirFill || ocho.fillPendiente, juce::dontSendNotification);

        if (mensaje.isNotEmpty() && juce::Time::getMillisecondCounter() - horaDelMensaje > 12000)
        {
            mensaje.clear();
            repaint();
        }
    }

    // El valor "crudo" del parámetro se pone al día después de avisarle a la ventana,
    // así que ahí todavía trae el anterior.
    int valorActual (const char* idParametro) const
    {
        const auto* parametro = ocho.parametros.getParameter (idParametro);
        return juce::roundToInt (parametro->convertFrom0to1 (parametro->getValue()));
    }

    void verPatron (int numero)
    {
        ocho.seguido = -1;
        enlacePatron.setValueAsCompleteGesture ((float) numero);
        ponerAlDia();       // si el parámetro ya traía ese número, nadie avisa
    }

    void dejarDeSeguir()
    {
        ocho.seguido = -1;
        ponerAlDia();
    }

    // Cambia de patrón solo cuando empieza otra sección, para que se pueda ver otro
    // mientras suena. Espera si se está editando: el cambio caería en otro patrón.
    void seguirLaRola()
    {
        if (valorActual ("modo") != OchoProcessor::cancion)
        {
            seccionVista = -1;
            return;
        }

        const int sonando = ocho.patronSonando;

        if (sonando == seccionVista || cuadricula.estaPintando() || panel.isVisible() || guardarPatron.isVisible() || menuAbierto)
            return;

        seccionVista = sonando;

        if (sonando >= 0 && sonando != ocho.numPatronEnPantalla())
        {
            ocho.seguido = sonando;
            cuadricula.pagina = 0;
            ponerAlDia();
        }
    }

    void ponerAlDia()
    {
        const int seguido = ocho.seguido;
        const int elegido = seguido >= 0 ? seguido : juce::jlimit (0, OchoProcessor::numPatrones - 1, valorActual ("patron"));
        const int numPasos = ocho.patrones[(size_t) elegido].numPasos;
        const int modoElegido = valorActual ("modo");

        if (elegido != elegidoVisto)
        {
            elegidoVisto = elegido;
            panel.setVisible (false);
            guardarPatron.setVisible (false);
        }

        for (int i = 0; i < OchoProcessor::numPatrones; ++i)
        {
            auto& boton = patrones[(size_t) i];
            boton.setToggleState (i == elegido, juce::dontSendNotification);
            // En modo Canción puede sonar uno que no es el que se ve.
            boton.setColour (juce::TextButton::textColourOffId, i == ocho.patronSonando ? color::acento : color::texto);
        }

        for (int i = 0; i < 3; ++i)
            compases[(size_t) i].setToggleState (numPasos == 16 << i, juce::dontSendNotification);

        for (int i = 0; i < 2; ++i)
        {
            paginas[(size_t) i].setVisible (numPasos > 32);
            paginas[(size_t) i].setToggleState (i == cuadricula.pagina, juce::dontSendNotification);
            modo[(size_t) i].setToggleState (i == modoElegido, juce::dontSendNotification);
        }

        const int numGenero = ocho.numGeneroElegido();
        genero.setButtonText (numGenero < 0 ? juce::String ("Cualquiera") : ocho.nombresDeGeneros()[numGenero]);
        deshacer.setEnabled (ocho.hayDeshacer());
        deshacer.setAlpha (ocho.hayDeshacer() ? 1.0f : 0.4f);

        for (int i = 0; i < numPistas; ++i)
        {
            auto& fila = filas[(size_t) i];
            fila.candado.setToggleState (ocho.pistaCerrada (i), juce::dontSendNotification);

            if (! fila.nombre.isBeingEdited())
                fila.nombre.setText (ocho.nombreDePista (i), juce::dontSendNotification);
        }

        repaint();
    }

    void decir (const juce::String& que)
    {
        mensaje = que;
        horaDelMensaje = juce::Time::getMillisecondCounter();
        repaint();
    }

    void mostrar (juce::PopupMenu& menu, juce::Component& junto, std::function<void (int)> alEscoger)
    {
        menu.setLookAndFeel (&estilo);
        menuAbierto = true;
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (junto),
                            [seguro = juce::Component::SafePointer<Interfaz> (this), alEscoger] (int opcion)
                            {
                                if (seguro == nullptr)
                                    return;

                                if (opcion > 0)
                                    alEscoger (opcion);

                                seguro->menuAbierto = false;
                            });
    }

    void menuDeGeneros()
    {
        juce::PopupMenu menu;
        menu.addSectionHeader (txt ("Reemplaza el patrón en pantalla"));
        const auto nombres = ocho.nombresDeGeneros();

        for (int i = 0; i < nombres.size(); ++i)
            menu.addItem (i + 1, nombres[i], true, i == ocho.numGeneroElegido());

        menu.addSeparator();
        menu.addItem (100, txt ("Cualquiera (Nuevo ritmo escoge)"), true, ocho.numGeneroElegido() < 0);
        mostrar (menu, genero, [this] (int opcion)
        {
            panel.setVisible (false);
            cuadricula.pagina = 0;

            if (opcion == 100)
            {
                ocho.elegirCualquierGenero();
            }
            else
            {
                decir (ocho.cargarGenero (opcion - 1));
            }
        });
    }

    void menuDeBiblioteca()
    {
        panel.setVisible (false);
        guardarPatron.setVisible (false);
        const auto archivos = ocho.patronesGuardados();
        juce::PopupMenu menu;
        menu.addItem (1, txt ("Guardar este patrón..."));
        menu.addItem (2, "Abrir la carpeta", ocho.carpetaDePatrones.isDirectory());
        menu.addSectionHeader (archivos.isEmpty() ? txt ("Todavía no hay patrones guardados") : txt ("Cargar en el patrón en pantalla"));

        for (int i = 0; i < archivos.size(); ++i)
            menu.addItem (100 + i, archivos[i].getFileNameWithoutExtension());

        mostrar (menu, biblioteca, [this, archivos] (int opcion)
        {
            if (opcion == 1)
            {
                const int numGenero = ocho.numGeneroElegido();
                guardarPatron.abrir (numGenero < 0 ? juce::String ("Mi ritmo") : ocho.nombresDeGeneros()[numGenero]);
            }
            else if (opcion == 2)
            {
                ocho.carpetaDePatrones.startAsProcess();
            }
            else
            {
                cuadricula.pagina = 0;
                decir (ocho.cargarDeBiblioteca (archivos[opcion - 100]));
            }
        });
    }

    void menuDePatron (int numero)
    {
        juce::PopupMenu menu;
        menu.addItem (1, "Copiar");
        menu.addItem (2, "Pegar", ocho.hayCopia());
        menu.addItem (3, "Limpiar");
        menu.addSeparator();
        menu.addItem (4, "Deshacer", ocho.hayDeshacer());
        mostrar (menu, patrones[(size_t) numero], [this] (int opcion)
        {
            panel.setVisible (false);
            if (opcion == 1)      ocho.copiarPatron();
            else if (opcion == 2) ocho.pegarPatron();
            else if (opcion == 3) ocho.limpiarPatron();
            else                  { ocho.deshacer(); mensaje.clear(); }
        });
    }

    void menuDePista (int pista)
    {
        juce::PopupMenu menu, tipos, notas;
        const auto& nombres = OchoProcessor::nombresDeTipos();

        for (int i = 0; i < nombres.size(); ++i)
            tipos.addItem (i + 1, nombres[i], true, i == (int) ocho.tipoDePista (pista));

        // FL le dice C5 a la nota 60.
        for (int nota = 36; nota <= 84; ++nota)
            notas.addItem (200 + nota, juce::MidiMessage::getMidiNoteName (nota, true, true, 5), true, nota == ocho.notaDePista (pista));

        menu.addSubMenu ("Tipo de sonido", tipos);
        menu.addSubMenu ("Nota que manda", notas);
        menu.addItem (100, "Cambiar nombre");
        mostrar (menu, filas[(size_t) pista].nombre, [this, pista] (int opcion)
        {
            if (opcion == 100)
            {
                filas[(size_t) pista].nombre.showEditor();
            }
            else if (opcion >= 200)
            {
                ocho.cambiarNota (pista, opcion - 200);
            }
            else
            {
                ocho.cambiarTipo (pista, (motor::Tipo) (opcion - 1));
                ocho.cambiarNombre (pista, OchoProcessor::nombresDeTipos()[opcion - 1]);
            }
        });
    }

    OchoProcessor& ocho;
    Estilo estilo;
    std::array<BotonConMenu, OchoProcessor::numPatrones> patrones;
    std::array<juce::TextButton, 3> compases;
    std::array<juce::TextButton, 2> paginas, modo;
    juce::TextButton genero, nuevo, fill, borrar, deshacer, biblioteca;
    juce::Slider humano;
    std::unique_ptr<Estado::SliderAttachment> enlaceHumano;
    std::array<Fila, numPistas> filas;
    Cuadricula cuadricula;
    PanelDePaso panel;
    PanelDeGuardar guardarPatron;
    juce::ParameterAttachment enlacePatron, enlaceModo;
    juce::TooltipWindow ayudas { this, 700 };
    juce::String mensaje;
    juce::uint32 horaDelMensaje = 0;
    int cambiosVistos = -1, pasoVisto = -1, sonandoVisto = -1, elegidoVisto = -1, seccionVista = -1;
    bool menuAbierto = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Interfaz)
};

//==============================================================================
OchoEditor::OchoEditor (OchoProcessor& procesador)
    : AudioProcessorEditor (procesador), interfaz (std::make_unique<Interfaz> (procesador))
{
    addAndMakeVisible (*interfaz);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) ancho / alto);
    setResizeLimits (ancho * 6 / 10, alto * 6 / 10, ancho * 2, alto * 2);
    setSize (ancho, alto);
}

OchoEditor::~OchoEditor() = default;

void OchoEditor::paint (juce::Graphics& g)
{
    g.fillAll (color::fondo);
}

void OchoEditor::resized()
{
    interfaz->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) ancho,
                                                          (float) getHeight() / (float) alto));
}
