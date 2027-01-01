#include "PluginEditor.h"
#include "Arrastre.h"
#include "Dibujos.h"

#include <functional>
#include <map>
#include <utility>

using juce::Colour;
using motor::numPistas;

namespace
{
constexpr int ancho = 1312, alto = 606;
constexpr int rejillaX = 288, rejillaY = 104, rejillaAncho = 812, filaAlto = 53;
constexpr int pieY = rejillaY + motor::numPistas * filaAlto;       // donde acaban las pistas

// En el orden en que se ofrecen.
constexpr motor::Tipo instrumentos[] = { motor::Tipo::kick, motor::Tipo::snare, motor::Tipo::clap, motor::Tipo::hatCerrado,
                                         motor::Tipo::hatAbierto, motor::Tipo::tom, motor::Tipo::crash, motor::Tipo::ride,
                                         motor::Tipo::shaker, motor::Tipo::percusion, motor::Tipo::bajo, motor::Tipo::efecto,
                                         motor::Tipo::otro };

namespace color
{
const Colour fondo { 0xff12131a }, panel { 0xff1b1d27 }, hueco { 0xff242734 }, huecoClaro { 0xff2d3141 };
const Colour borde { 0xff363b4d }, texto { 0xffeceef5 }, tenue { 0xff8d94ab }, acento { 0xffffb547 };
const Colour alerta { 0xffff8272 };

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

// El dibujo del instrumento de la pista.
struct BotonDeDibujo final : juce::Button
{
    BotonDeDibujo() : juce::Button ("instrumento") {}

    void paintButton (juce::Graphics& g, bool encima, bool) override
    {
        const auto area = getLocalBounds().toFloat();
        g.setColour ((encima ? color::huecoClaro : color::hueco).interpolatedWith (tono, brillo * 0.6f));
        g.fillRoundedRectangle (area, 7.0f);
        dibujos::pintar (g, tipo, area.reduced (5.0f), tono.brighter (encima ? 0.3f : 0.0f).interpolatedWith (juce::Colours::white, brillo));
    }

    motor::Tipo tipo = motor::Tipo::otro;
    Colour tono;
    float brillo = 0.0f;        // prende cuando se toca su pad
};

// El sonido que suena en la pista, en chiquito.
struct BotonDeSonido final : juce::Button
{
    BotonDeSonido() : juce::Button ("sonido") {}

    void paintButton (juce::Graphics& g, bool encima, bool) override
    {
        g.setColour (encima ? color::texto : color::tenue);
        g.setFont (letra (12.0f));
        g.drawText (texto, getLocalBounds(), juce::Justification::centredLeft);
    }

    void poner (const juce::String& nuevo)
    {
        if (texto != nuevo)
        {
            texto = nuevo;
            repaint();
        }
    }

    juce::String texto;
};

struct BotonDeFlecha final : juce::Button
{
    explicit BotonDeFlecha (bool haciaAdelante) : juce::Button ("flecha"), adelante (haciaAdelante) {}

    void paintButton (juce::Graphics& g, bool encima, bool abajo) override
    {
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (abajo ? color::acento : encima ? color::huecoClaro : color::hueco);
        g.fillRoundedRectangle (area, 5.0f);

        const auto c = area.getCentre();
        const float lado = adelante ? 1.0f : -1.0f;
        juce::Path punta;
        punta.startNewSubPath (c.x - 2.2f * lado, c.y - 4.5f);
        punta.lineTo (c.x + 2.4f * lado, c.y);
        punta.lineTo (c.x - 2.2f * lado, c.y + 4.5f);
        g.setColour (abajo ? color::fondo : color::texto);
        g.strokePath (punta, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const bool adelante;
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
// Fuerza y afinación de una pista que es capa de otra.
class PanelDeCapa final : public juce::Component
{
public:
    explicit PanelDeCapa (OchoProcessor& o) : ocho (o)
    {
        for (auto* s : { &fuerza, &afinacion })
        {
            s->setSliderStyle (juce::Slider::LinearHorizontal);
            s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 22);
            s->onValueChange = [this] { guardar(); };
            s->onDragEnd = [this] { ocho.avisarCambio(); ocho.oirCapa (pista); };
            addAndMakeVisible (s);
        }

        fuerza.setComponentID ("fuerzaDeCapa");
        fuerza.setRange (5.0, 100.0, 1.0);
        fuerza.setDoubleClickReturnValue (true, motor::Capa().fuerza);
        fuerza.setTooltip (txt ("Qué tan fuerte pega contra la otra pista"));
        afinacion.setComponentID ("afinacionDeCapa");
        afinacion.setRange (-12.0, 12.0, 1.0);
        afinacion.setDoubleClickReturnValue (true, 0.0);
        afinacion.setTooltip (txt ("Más grave o más aguda, en semitonos"));
        quitar.setButtonText ("Quitar capa");
        quitar.onClick = [this] { setVisible (false); if (alQuitar != nullptr) alQuitar (pista); };
        cerrar.setButtonText ("Listo");
        cerrar.onClick = [this] { setVisible (false); };
        addAndMakeVisible (quitar);
        addAndMakeVisible (cerrar);
        setSize (300, 146);
    }

    std::function<void (int)> alQuitar;

    void abrir (int nuevaPista)
    {
        pista = nuevaPista;
        patron = ocho.numPatronEnPantalla();
        const auto capa = ocho.capaDePista (pista);
        de = capa.de;
        fuerza.setValue (capa.fuerza, juce::dontSendNotification);
        afinacion.setValue (capa.afinacion, juce::dontSendNotification);
        fuerza.setColour (juce::Slider::trackColourId, color::pistas[pista]);
        afinacion.setColour (juce::Slider::trackColourId, color::pistas[pista]);
        setVisible (de >= 0);
        toFront (false);
        repaint();
    }

    // Deshacer u otro patrón la pueden dejar sin capa que ajustar.
    void actualizar()
    {
        if (isVisible() && (patron != ocho.numPatronEnPantalla() || ocho.capaDePista (pista).de != de))
            setVisible (false);
    }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (color::panel);
        g.fillRoundedRectangle (area, 10.0f);
        g.setColour (color::pistas[pista]);
        g.drawRoundedRectangle (area, 10.0f, 1.5f);
        g.setFont (letra (15.0f, true));
        g.drawText (ocho.nombreDePista (pista) + ", capa de " + ocho.nombreDePista (juce::jmax (0, de)), 14, 8, 272, 24,
                    juce::Justification::centredLeft);
        g.setColour (color::tenue);
        g.setFont (letra (13.0f));
        g.drawText ("Fuerza", 14, 40, 84, 24, juce::Justification::centredLeft);
        g.drawText (txt ("Afinación"), 14, 70, 84, 24, juce::Justification::centredLeft);
    }

    void resized() override
    {
        fuerza.setBounds (92, 40, 200, 24);
        afinacion.setBounds (92, 70, 200, 24);
        quitar.setBounds (14, 108, 110, 26);
        cerrar.setBounds (206, 108, 80, 26);
    }

private:
    void guardar()  { ocho.ajustarCapa (patron, pista, (int) fuerza.getValue(), (int) afinacion.getValue()); }

    OchoProcessor& ocho;
    juce::Slider fuerza, afinacion;
    juce::TextButton quitar, cerrar;
    int pista = 0, patron = 0, de = -1;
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
// Captura una vuelta del patrón de cada canal del Mixer y la deja arrastrar al playlist.
class PanelDeAudio final : public juce::Component
{
public:
    explicit PanelDeAudio (OchoProcessor& o) : ocho (o)
    {
        for (int i = 0; i < 2; ++i)
        {
            auto& boton = puntos[(size_t) i];
            boton.setButtonText (i == compartido::limpio ? "Limpio" : "Con efectos");
            boton.onClick = [this, i] { punto = i; nota.clear(); actualizar(); };
            addAndMakeVisible (boton);
        }

        capturar.setComponentID ("capturar");
        capturar.setColour (juce::TextButton::buttonColourId, Colour { 0xff7c5cff });
        capturar.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        capturar.onClick = [this]
        {
            aviso.clear();
            nota.clear();

            if (ocho.captura.enCurso())
                ocho.captura.cancelar();
            else
                aviso = ocho.capturar();

            // Que vea lo que se está grabando, aunque no fuera lo que tenía escogido.
            if (! ocho.captura.hayPuentes (punto) && ocho.captura.hayPuentes (1 - punto))
                punto = 1 - punto;

            actualizar();
        };
        carpeta.setButtonText ("Abrir la carpeta");
        carpeta.onClick = [this]
        {
            ocho.captura.carpeta.createDirectory();
            ocho.captura.carpeta.startAsProcess();
        };
        cerrar.setButtonText ("Cerrar");
        cerrar.onClick = [this] { setVisible (false); };
        addAndMakeVisible (capturar);
        addAndMakeVisible (carpeta);
        addAndMakeVisible (cerrar);
        globo.setColour (juce::BubbleComponent::backgroundColourId, color::panel);
        globo.setColour (juce::BubbleComponent::outlineColourId, color::acento);
        globo.setAlwaysOnTop (true);
        setComponentID ("panelDeAudio");
        setSize (640, 436);
    }

    void abrir()
    {
        aviso.clear();
        nota.clear();
        // Con efectos es el que suena igual que en vivo; si le falta el del Master, ahí se lo dice.
        const auto& captura = ocho.captura;
        punto = captura.sePuedeArrastrar (compartido::limpio) && ! captura.sePuedeArrastrar (compartido::conEfectos) ? compartido::limpio
                                                                                                                     : compartido::conEfectos;
        actualizar();
        setVisible (true);
        toFront (false);
    }

    void actualizar()
    {
        capturar.setButtonText (ocho.captura.enCurso() ? "Cancelar" : "Capturar");

        for (int i = 0; i < 2; ++i)
            puntos[(size_t) i].setToggleState (i == punto, juce::dontSendNotification);

        repaint();
    }

    juce::Rectangle<int> fila (int canal) const         { return { 16, 116 + canal * 32, 608, 29 }; }
    juce::Rectangle<int> todas() const                  { return { 16, 382, 300, 38 }; }
    juce::Rectangle<int> todoJunto() const              { return { 324, 382, 300, 38 }; }

    // Lo que se arrastra desde ese lugar; vacío = nada.
    juce::StringArray archivosEn (juce::Point<int> p)
    {
        if (todas().contains (p))       return ocho.captura.archivosDeTodas (punto);
        if (todoJunto().contains (p))   return ocho.captura.archivoDeTodoJunto (punto);

        for (int i = 0; i < compartido::numCanales; ++i)
            if (fila (i).contains (p))
                return ocho.captura.archivoDe (i, punto);

        return {};
    }

    void mouseDown (const juce::MouseEvent&) override   { arrastrando = false; }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (arrastrando || e.getDistanceFromDragStart() < 6 || ! sePuedeEn (e.getMouseDownPosition()))
            return;

        arrastrando = true;
        aviso.clear();
        nota.clear();
        const auto archivos = archivosEn (e.getMouseDownPosition());

        if (archivos.isEmpty())
        {
            aviso = txt ("No se pudo guardar el audio en Documentos. Revisa que haya espacio en el disco.");
            repaint();
            return;
        }

        arrastre::empezar (
            [archivos, enElRack = juce::StringArray()] (void* ventana) mutable
            {
                if (Captura::dondeCayo (ventana) != Captura::enElRack)
                    return archivos;

                if (enElRack.isEmpty())
                    enElRack = Captura::paraElRack (archivos);

                return enElRack;
            },
            [seguro = juce::Component::SafePointer<PanelDeAudio> (this)] (void* ventana)
            {
                if (seguro != nullptr)
                    seguro->handleCommandMessage (Captura::dondeCayo (ventana));
            });
    }

    // Ya se soltó, y dónde cayó (Captura::Cayo). En el playlist el plugin se calla, para que no suene
    // doble. En el Channel Rack todavía no suena: le dice qué falta, junto al mouse, porque esa ventana
    // puede tapar esta.
    void handleCommandMessage (int cayo) override
    {
        if (cayo == Captura::enElPlaylist)
            ocho.callarPorElAudio();

        if (cayo == Captura::enElRack)
        {
            nota = txt ("Quedó en el Channel Rack, al mismo volumen. Pícale al paso 1 para que suene.");

            if (isShowing())
            {
                juce::AttributedString texto;
                texto.append (txt ("Quedó en el Channel Rack, al mismo volumen. Pícale al paso 1, con tu patrón de FL del mismo largo. "
                                   "Para no oírlo doble, pon el plugin en Canción."), letra (15.0f), color::texto);
                const auto lugar = juce::Desktop::getMousePosition();
                globo.setTopLeftPosition (lugar);
                globo.addToDesktop (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresKeyPresses);
                globo.getPeer()->setCurrentRenderingEngine (0);
                globo.showAt ({ lugar.x, lugar.y, 1, 1 }, texto, 10000);
            }
        }

        repaint();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (sePuedeEn (e.getPosition()) ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (color::panel);
        g.fillRoundedRectangle (area, 10.0f);
        g.setColour (color::acento);
        g.drawRoundedRectangle (area, 10.0f, 1.5f);
        g.setFont (letra (18.0f, true));
        g.drawText ("Audio al playlist", 16, 10, 300, 28, juce::Justification::centredLeft);
        g.setColour (hayFalla() ? color::alerta : color::texto);
        g.setFont (letra (14.0f));
        g.drawText (estado(), 16, 86, 608, 24, juce::Justification::centredLeft);

        for (int i = 0; i < compartido::numCanales; ++i)
            pintarFila (g, i);

        pintarTodas (g, todas(), "Todas, cada una en su track");
        pintarTodas (g, todoJunto(), "Todo junto en un solo audio");
    }

    void resized() override
    {
        cerrar.setBounds (540, 12, 84, 28);
        carpeta.setBounds (402, 12, 130, 28);
        puntos[0].setBounds (16, 48, 110, 32);
        puntos[1].setBounds (132, 48, 110, 32);
        capturar.setBounds (464, 48, 160, 32);
    }

private:
    bool hayFalla() const       { return aviso.isNotEmpty() || (ocho.captura.comoVa() == Captura::fallo); }

    bool sePuedeEn (juce::Point<int> p) const
    {
        if (todas().contains (p) || todoJunto().contains (p))
            return ocho.captura.sePuedeArrastrar (punto);

        for (int i = 0; i < compartido::numCanales; ++i)
            if (fila (i).contains (p))
                return ocho.captura.pista (i, punto).suena();

        return false;
    }

    juce::String estado() const
    {
        const auto& captura = ocho.captura;

        if (aviso.isNotEmpty() || nota.isNotEmpty())
            return aviso.isNotEmpty() ? aviso : nota;

        if (! captura.hayPuentes (punto) && ! captura.sePuedeArrastrar (punto))
            return txt (punto == compartido::limpio ? "Para el audio limpio, pon un Omni Drum Audio en tu bus de baterías, en la primera ranura."
                                                    : "Para que suene igual que en vivo, pon un Omni Drum Audio en el Master, en la primera ranura.");

        if (const auto va = captura.avance(); va.isNotEmpty() && ocho.pasoActual >= 0)
            return "Grabando " + va + ". No le des Stop.";

        switch (captura.comoVa())
        {
            case Captura::esperando:  return txt (ocho.pasoActual < 0 ? "Dale Play en FL. Captura sola en la segunda vuelta del patrón."
                                                                      : "Espera: captura cuando el patrón vuelva a empezar.");
            case Captura::capturando: return "Capturando. No le des Stop.";
            case Captura::igualando:  return txt ("Ya se grabó. Un momento: está igualando las pistas con Todo junto.");
            case Captura::lista:
                if (captura.sePuedeArrastrar (punto) && (int) ocho.parametros.getRawParameterValue ("modo")->load() == OchoProcessor::cancion)
                    return txt ("El plugin está callado para que oigas solo tus audios. Pica Libre para seguir tu ritmo.");

                return txt (! captura.sePuedeArrastrar (punto) ? "No se oyó nada. Revisa que tu ritmo suene en el Mixer y captura otra vez."
                            : punto == compartido::conEfectos
                                ? (captura.hayMaster() ? "Listo. Arrástralo y déjalo en el Master: suena igual que en vivo."
                                                       : "Listo. Arrastra una pista al playlist, o usa los dos de abajo.")
                                : (captura.hayMaster() ? "Listo. Va sin los efectos de tu bus: al soltarlo, mándalo a ese canal del Mixer."
                                                       : "Listo. Va sin los efectos de tus buses: para que suene igual que en vivo, pon un Omni Drum Audio en el Master."));
            case Captura::fallo:      return captura.porQueFallo();
            case Captura::nada:       break;
        }

        return txt (captura.hayMaster() || punto == compartido::limpio ? "Pica Capturar y dale Play en FL."
                                                                       : "Pica Capturar y dale Play. Si tus buses traen efectos, pon un Omni Drum Audio en el Master.");
    }

    void pintarFila (juce::Graphics& g, int canal) const
    {
        const auto& p = ocho.captura.pista (canal, punto);
        const bool deUna = ocho.captura.deUnaEnUna();
        const bool hay = deUna ? ocho.captura.hayPuentes (punto) : ocho.captura.hayPuente (canal, punto);
        const auto r = fila (canal);
        const auto tono = color::pistas[canal];
        g.setColour (p.suena() ? color::huecoClaro : color::hueco.withAlpha (hay ? 1.0f : 0.45f));
        g.fillRoundedRectangle (r.toFloat(), 6.0f);

        if (! hay && ! p.hay())
            return;

        g.setColour (tono);
        g.fillRoundedRectangle (r.toFloat().withWidth (4.0f), 2.0f);
        g.setColour (color::texto);
        g.setFont (letra (14.0f, true));
        g.drawText (p.hay() ? p.nombre : deUna ? ocho.nombreDePista (canal) : ocho.captura.nombreDelCanal (canal), r.getX() + 14, r.getY(), 150, r.getHeight(), juce::Justification::centredLeft);

        if (! p.hay())
            return;

        if (! p.suena())
        {
            g.setColour (color::tenue);
            g.setFont (letra (13.0f));
            g.drawText ("Callada", r.getX() + 176, r.getY(), 200, r.getHeight(), juce::Justification::centredLeft);
            return;
        }

        // La forma del sonido, una raya por punto.
        const int x0 = r.getX() + 176, w = r.getRight() - 10 - x0, total = p.sonido.getNumSamples();
        const float centro = (float) r.getCentreY(), alta = (float) r.getHeight() * 0.5f - 3.0f;
        g.setColour (tono);

        for (int x = 0; x < w; ++x)
        {
            const int a = (int) ((juce::int64) x * total / w), b = (int) ((juce::int64) (x + 1) * total / w);
            const float h = juce::jmax (0.5f, alta * p.sonido.getMagnitude (a, juce::jmax (1, b - a)) / p.pico);
            g.fillRect ((float) (x0 + x), centro - h, 1.0f, 2.0f * h);
        }
    }

    void pintarTodas (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& que) const
    {
        const bool puede = ocho.captura.sePuedeArrastrar (punto);
        g.setColour (puede ? color::acento : color::hueco);
        g.fillRoundedRectangle (r.toFloat(), 6.0f);
        g.setColour (puede ? color::fondo : color::tenue);
        g.setFont (letra (14.0f, true));
        g.drawText (que, r, juce::Justification::centred);
    }

    OchoProcessor& ocho;
    std::array<juce::TextButton, 2> puntos;
    juce::TextButton capturar, carpeta, cerrar;
    juce::BubbleMessageComponent globo;
    juce::String aviso, nota;
    int punto = compartido::conEfectos;
    bool arrastrando = false;
};

//==============================================================================
constexpr const char* seCorto = "La abriste con el ritmo sonando y pudo quedar cortada. Ábrela otra vez.";

// De qué librerías salen los sonidos y, una vez por rola, los pasos para que Omnisphere abra
// la lista.
class PanelDeLibrerias final : public juce::Component
{
public:
    explicit PanelDeLibrerias (OchoProcessor& o) : ocho (o)
    {
        const auto poner = [this] (juce::TextButton& boton, const juce::String& texto, std::function<void()> alPicar)
        {
            boton.setButtonText (texto);
            boton.onClick = std::move (alPicar);
            addChildComponent (boton);
        };

        poner (todas, "Todas", [this] { marcar (true); });
        poner (ninguna, "Ninguna", [this] { marcar (false); });
        poner (verPasos, {}, [this] { abrirPasos(); });
        poner (buscar, "Buscar la carpeta STEAM", [this] { buscarCarpeta(); });
        poner (listo, "Listo", [this]
        {
            const bool escogio = ! ocho.libreriasElegidas().isEmpty();

            if (escogio && (ocho.faltaAbrirLista() || ocho.listaDeSonidos()->cuantos() == 0))
            {
                abrirPasos();
                return;
            }

            setVisible (false);

            if (escogio)
                alEscoger();
        });
        poner (nuevos, "Nuevos sonidos", [this] { alPedirSonidos(); });
        poner (ahoraNo, "Ahora no", [this] { ocho.dejarLaDeAntes(); setVisible (false); });
        poner (yaLaAbri, txt ("Ya la abrí"), [this]
        {
            // Sin abrirla, los sonidos no cambian y no hay cómo saber por qué. A la segunda le
            // cree, por si su Windows no apunta las lecturas.
            if (insistir || ocho.omnisphereLeyoLaLista())
            {
                yaQuedo();
                return;
            }

            insistir = true;
            repaint();
        });

        nuevos.setColour (juce::TextButton::buttonColourId, Colour { 0xff7c5cff });     // como en la ventana
        nuevos.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        yaLaAbri.setColour (juce::TextButton::buttonColourId, color::acento);
        yaLaAbri.setColour (juce::TextButton::textColourOffId, color::fondo);
        buscar.setColour (juce::TextButton::buttonColourId, color::acento);
        buscar.setColour (juce::TextButton::textColourOffId, color::fondo);
        verPasos.setColour (juce::TextButton::buttonColourId, color::panel);
    }

    std::function<void()> alPedirSonidos, alEscoger, alTerminar;
    std::function<void (juce::Component& boton)> alPicarOtro;   // pregunta en qué pista usarla

    void abrir (const juce::String& motivo = {})
    {
        ensenar (false, motivo);
    }

    // Si hace falta, primero hace la lista.
    void abrirPasos (const juce::String& motivo = {})
    {
        if (ocho.faltaAbrirLista() && ! ocho.listaEnDuda() && ocho.loQueFalta().isEmpty())
        {
            ocho.reponerLista();
        }
        else if (const auto error = ocho.hacerLista(); error.isNotEmpty())
        {
            abrir (error);
            return;
        }

        insistir = false;
        ensenar (true, motivo);
    }

    bool enLosPasos() const     { return isVisible() && pasos; }

    // Omnisphere ya la abrió. Si anda escogiendo librerías, no lo interrumpe.
    void yaQuedo()
    {
        ocho.yaAbrioLista();

        if (enLosPasos())
            setVisible (false);
        else if (isVisible())
            contar();

        alTerminar();
    }

    // Con otros instrumentos cambian las librerías que sirven.
    void actualizar()
    {
        if (isVisible())
            ensenar (false, {});
    }

    void visibilityChanged() override
    {
        if (isVisible())
            return;

        ocho.dejarDeEstrenar();
        ocho.dejarDeCallar();
    }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (color::panel);
        g.fillRoundedRectangle (area, 10.0f);
        g.setColour (color::acento);
        g.drawRoundedRectangle (area, 10.0f, 1.5f);

        int y = 12;
        const auto linea = [&] (const juce::String& t, Colour tono, float tamano, bool negrita, int h)
        {
            g.setColour (tono);
            g.setFont (letra (tamano, negrita));
            g.drawText (t, margen, y, getWidth() - 2 * margen, h, juce::Justification::centredLeft);
            y += h;
        };

        if (pasos)
        {
            linea ("Falta un paso en Omnisphere", color::acento, 18.0f, true, 28);
            linea (aviso.isNotEmpty() ? aviso : txt ("Es para que el plugin le pueda cambiar los sonidos."), color::texto, 14.0f, false, 22);
            linea (txt ("Callado hasta que la abras: si algo suena mientras la abre, se corta y los sonidos no cambian."), color::alerta, 14.0f, false, 22);
            y += 10;
            linea (txt ("1.  Dale Stop a FL y no toques ni los pads ni las teclas."), color::texto, 15.0f, false, 27);
            linea (txt ("2.  En la ventana de Omnisphere, clic derecho en una parte vacía."), color::texto, 15.0f, false, 27);
            linea ("3.  MIDI Learn and Automation  >  Load Template.", color::texto, 15.0f, false, 27);
            linea (txt ("4.  Abre \"Ultimate Omni Drum Design\" y regresa aquí."), color::texto, 15.0f, false, 27);
            y += 8;
            linea (txt ("Para el Mixer: engrane de su ventana  >  Processing  >  Auto map outputs."), color::tenue, 14.0f, false, 21);
            linea (txt ("Reemplaza las asignaciones MIDI de ese Omnisphere. Al abrir la rola, FL se detiene unos ")
                       + juce::String (ocho.listaDeSonidos()->pausa(), 1) + " segundos.", color::tenue, 14.0f, false, 21);

            if (ocho.ponerAlAbrir)
                linea (txt ("Al regresar cambian los sonidos de tus pistas. A la que no quieras, ciérrale su candado."), color::tenue, 14.0f, false, 21);
            else
                y += 21;

            y += 6;

            if (insistir)
                linea (txt ("Omnisphere todavía no la abre. Haz los pasos 1 a 4. Si ya los hiciste, pica otra vez."), color::alerta, 14.0f, true, 24);

            return;
        }

        linea (txt ("Escoge tus librerías"), color::acento, 18.0f, true, 28);

        if (librerias.isEmpty())
        {
            linea (txt ("No aparecen las librerías de Omnisphere en:"), color::texto, 14.0f, false, 24);
            linea (ocho.carpetaDeOmnisphere.getFullPathName(), color::tenue, 13.0f, false, 24);
            linea (aviso.isNotEmpty() ? aviso : txt ("Si la carpeta STEAM está en otro disco, búscala aquí. Solo se hace una vez."),
                   aviso.isNotEmpty() ? color::alerta : color::texto, 14.0f, false, 24);
            return;
        }

        linea (aviso.isNotEmpty() ? aviso : txt ("Las flechas y Nuevos sonidos solo usan las que escojas. Cámbialas cuando quieras."),
               aviso.isNotEmpty() ? color::texto : color::tenue, 14.0f, false, 22);

        for (const auto& grupo : grupos)
        {
            y = grupo.y;
            linea (grupo.nombre, color::tenue, 12.0f, true, altoDeTitulo);
        }

        y = getHeight() - 98;
        linea (cuenta, color::texto, 14.0f, true, 22);
        linea (nota, falta ? color::acento : color::tenue, 14.0f, false, 22);
    }

    void resized() override
    {
        const int abajo = getHeight() - 42, derecha = getWidth() - margen;
        int y = primerGrupo;
        grupos.clear();

        for (int cual = 0; cual < 3; ++cual)
        {
            int n = 0;

            for (auto* boton : librerias)
                if (grupoDe (*boton) == cual)
                {
                    boton->setBounds (margen + n % columnas * (botonAncho + 8), y + altoDeTitulo + n / columnas * altoDeFila, botonAncho, 27);
                    ++n;
                }

            if (n > 0)
            {
                grupos.push_back ({ txt (cual == 0 ? "BATERÍA" : cual == 1 ? "SOLO TRAEN BAJO" : "VOCES, TECLAS, PADS Y MÁS: PARA UNA PISTA CON OTRO"), y });
                y += altoDeTitulo + (n + columnas - 1) / columnas * altoDeFila + 6;
            }
        }

        ninguna.setBounds (derecha - 84, 14, 84, 25);
        todas.setBounds (derecha - 84 - 8 - 84, 14, 84, 25);
        verPasos.setBounds (margen, abajo, 206, 28);
        buscar.setBounds (margen, abajo, 206, 28);
        listo.setBounds (derecha - 140 - 8 - 84, abajo, 84, 28);
        nuevos.setBounds (derecha - 140, abajo, 140, 28);
        ahoraNo.setBounds (derecha - 130 - 8 - 96, abajo, 96, 28);
        yaLaAbri.setBounds (derecha - 130, abajo, 130, 28);
    }

private:
    static constexpr int margen = 20, columnas = 4, botonAncho = 220, primerGrupo = 72, altoDeTitulo = 22, altoDeFila = 32;
    struct Grupo { juce::String nombre; int y; };

    static int grupoDe (const juce::Component& boton)   { return boton.getProperties()["grupo"]; }

    void ensenar (bool losPasos, const juce::String& motivo)
    {
        pasos = losPasos;
        aviso = motivo;

        if (pasos)
            ocho.callar();
        else
            ocho.dejarDeCallar();

        if (! pasos)
            llenar();

        for (auto* boton : librerias)
            boton->setVisible (! pasos);

        const bool hay = ! pasos && ! librerias.isEmpty();
        todas.setVisible (hay);
        ninguna.setVisible (hay);
        nuevos.setVisible (hay);
        buscar.setVisible (! pasos && librerias.isEmpty());
        verPasos.setVisible (false);        // contar dice si va
        listo.setVisible (! pasos);
        ahoraNo.setVisible (pasos);
        yaLaAbri.setVisible (pasos);
        contar();

        int filas = 0, titulos = 0;
        for (int cual = 0; cual < 3; ++cual)
        {
            const auto n = (int) std::count_if (librerias.begin(), librerias.end(), [cual] (const auto* boton) { return grupoDe (*boton) == cual; });
            filas += (n + columnas - 1) / columnas;
            titulos += n > 0 ? 1 : 0;
        }

        setSize (pasos ? 660 : columnas * (botonAncho + 8) - 8 + 2 * margen,
                 pasos ? 351 : primerGrupo + titulos * (altoDeTitulo + 6) + filas * altoDeFila + 104);
        setTopLeftPosition ((ancho - getWidth()) / 2, (alto - getHeight()) / 2);
        resized();
        setVisible (true);
        toFront (false);
        repaint();
    }

    void buscarCarpeta()
    {
        buscador = std::make_unique<juce::FileChooser> (txt ("Escoge la carpeta STEAM de Omnisphere"), ocho.carpetaDeOmnisphere.getParentDirectory());
        buscador->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                               [este = juce::Component::SafePointer<PanelDeLibrerias> (this)] (const juce::FileChooser& cual)
        {
            if (este != nullptr && cual.getResult() != juce::File())
                este->abrir (este->ocho.usarCarpeta (cual.getResult()));
        });
    }

    void llenar()
    {
        const auto tipos = ocho.tiposDePistas();
        const auto elegidas = ocho.libreriasElegidas();
        const bool hayOtro = std::find (tipos.begin(), tipos.end(), motor::Tipo::otro) != tipos.end();
        librerias.clear();

        // Del disco y no de su lista: así salen también las que instaló después.
        previa = std::make_shared<const sonidos::Lista> (sonidos::armarLista (ocho.catalogo(), elegidas, tipos, {}));

        for (const auto& nombre : previa->librerias)
        {
            int deBateria = 0, bajos = 0;

            for (size_t i = 0; i < tipos.size(); ++i)
                if (tipos[i] != motor::Tipo::otro)
                    (tipos[i] == motor::Tipo::bajo ? bajos : deBateria)
                        += (int) std::count_if (previa->pistas[i].begin(), previa->pistas[i].end(), [&nombre] (const auto& s) { return s.vieneEn (nombre); });

            const int cuantos = deBateria + bajos;
            const bool sirve = cuantos > 0 || hayOtro;
            auto* boton = librerias.add (new juce::TextButton());
            boton->setName (nombre);
            boton->setButtonText (cuantos > 0 ? nombre + "  " + juce::String (cuantos) : nombre);
            boton->getProperties().set ("grupo", deBateria > 0 ? 0 : bajos > 0 ? 1 : 2);
            boton->setColour (juce::TextButton::textColourOffId, sirve ? color::texto : color::tenue);
            boton->setClickingTogglesState (sirve);
            boton->setToggleState (sirve && elegidas.contains (nombre), juce::dontSendNotification);
            boton->onClick = [this, boton, sirve]
            {
                if (sirve)
                    guardar();
                else
                    alPicarOtro (*boton);
            };
            addAndMakeVisible (boton);
        }
    }

    void marcar (bool prendidas)
    {
        for (auto* boton : librerias)
            if (boton->getClickingTogglesState())
                boton->setToggleState (prendidas, juce::dontSendNotification);

        guardar();
    }

    void guardar()
    {
        juce::StringArray nombres;
        for (const auto* boton : librerias)
            if (boton->getToggleState())
                nombres.add (boton->getName());

        aviso.clear();
        ocho.elegirLibrerias (nombres);
        contar();
    }

    // Lo que dice abajo, según las que trae escogidas.
    void contar()
    {
        if (pasos || previa == nullptr)
            return;

        const auto elegidas = ocho.libreriasElegidas();
        const auto actual = ocho.listaDeSonidos();
        const auto faltan = ocho.loQueFalta();
        juce::StringArray sinNada;
        int cuantos = 0;
        bool hayOtro = false;

        for (int i = 0; i < numPistas; ++i)
        {
            if (previa->tipos[(size_t) i] == motor::Tipo::otro)
            {
                hayOtro = true;     // trae cientos por librería: solo se cuentan al hacer la lista
                continue;
            }

            const auto& suyos = previa->pistas[(size_t) i];
            const auto n = (int) std::count_if (suyos.begin(), suyos.end(), [&elegidas] (const auto& s)
            {
                return std::any_of (elegidas.begin(), elegidas.end(), [&s] (const auto& cual) { return s.vieneEn (cual); });
            });
            cuantos += n;

            if (n == 0)
                sinNada.add (ocho.nombreDePista (i));
        }

        const bool hayLista = actual->cuantos() > 0;
        const auto deBateria = juce::String (cuantos) + " sonidos para tus pistas";
        falta = hayLista && (ocho.faltaAbrirLista() || ! faltan.isEmpty());
        cuenta = elegidas.isEmpty() ? txt ("Escoge al menos una.")
               : ! hayOtro          ? deBateria + "."
               : cuantos > 0        ? deBateria + txt (", más los de Otro.") : txt ("Solo traen sonidos para Otro.");
        nota = elegidas.isEmpty()        ? juce::String()
             : ! falta                   ? sinNada.isEmpty() ? juce::String() : "No traen " + sinNada.joinIntoString (", ") + "."
             : ocho.faltaAbrirLista()    ? txt ("Falta un paso en Omnisphere para que te cambie los sonidos.")
                                         : txt ("En esta rola Omnisphere todavía no trae los sonidos de ") + faltan.joinIntoString (", ") + ".";
        verPasos.setButtonText (ocho.faltaAbrirLista() ? juce::String ("Ver los pasos") : txt (falta ? "Agregar" : "¿No cambian los sonidos?"));
        verPasos.setColour (juce::TextButton::textColourOffId, falta ? color::acento : color::tenue);
        verPasos.setVisible (hayLista && ! elegidas.isEmpty() && ! librerias.isEmpty());
        nuevos.setEnabled (! elegidas.isEmpty());
        nuevos.setAlpha (elegidas.isEmpty() ? 0.4f : 1.0f);
        repaint();
    }

    OchoProcessor& ocho;
    juce::OwnedArray<juce::TextButton> librerias;
    juce::TextButton todas, ninguna, verPasos, buscar, listo, nuevos, ahoraNo, yaLaAbri;
    std::unique_ptr<juce::FileChooser> buscador;
    std::vector<Grupo> grupos;
    std::shared_ptr<const sonidos::Lista> previa;       // lo que hay para sus pistas, aunque Omnisphere no lo traiga
    juce::String aviso, cuenta, nota;
    bool pasos = false, insistir = false, falta = false;
};

//==============================================================================
class Cuadricula final : public juce::Component
{
public:
    // Pinta también el fondo de las filas: así, al mover la luz, no se dibuja lo que está atrás.
    explicit Cuadricula (OchoProcessor& o) : ocho (o)     { setOpaque (true); }

    std::function<void (int, int, juce::Rectangle<int>)> alClicDerecho;
    std::function<void (int, juce::Rectangle<int>)> alPicarCapa;
    std::function<void()> alTocar;
    bool estaPintando() const   { return pintando; }
    int pagina = 0;         // solo con 4 compases: 0 = 1 y 2, 1 = 3 y 4

    int pasosVisibles() const   { return juce::jmin (32, ocho.patronEnPantalla().numPasos.load()); }
    int primerPaso() const      { return ocho.patronEnPantalla().numPasos > 32 ? pagina * 32 : 0; }

    void paint (juce::Graphics& g) override
    {
        const auto& patron = ocho.patronEnPantalla();
        const int visibles = pasosVisibles(), primero = primerPaso();
        const int sonando = ocho.patronSonando == ocho.numPatronEnPantalla() ? luz - primero : -1;

        g.fillAll (color::fondo);
        g.setColour (color::panel);
        for (int pista = 0; pista < numPistas; ++pista)
            g.fillRect (0, pista * filaAlto + 3, getWidth(), filaAlto - 6);

        for (int columna = 0; columna < visibles; ++columna)
        {
            if (! g.clipRegionIntersects (tira (columna)))
                continue;

            if (columna == sonando)
            {
                g.setColour (color::texto.withAlpha (0.10f));
                g.fillRoundedRectangle (celda (0, columna).getUnion (celda (numPistas - 1, columna)).expanded (1.0f), 5.0f);
            }

            for (int pista = 0; pista < numPistas; ++pista)
            {
                const auto capa = patron.leerCapa (pista);
                auto paso = patron.leer (capa.de < 0 ? pista : capa.de, primero + columna);

                if (capa.de >= 0)
                    paso.fuerza = paso.fuerza * capa.fuerza / 100;

                pintarPaso (g, paso, pista, columna, columna == sonando, capa.de >= 0);
            }
        }

        // Sus golpes son los de la otra pista: aquí se ven, pero no se editan.
        for (int pista = 0; pista < numPistas; ++pista)
            if (const auto capa = patron.leerCapa (pista); capa.de >= 0)
            {
                auto que = "Capa de " + ocho.nombreDePista (capa.de) + "    Fuerza " + juce::String (capa.fuerza);

                if (capa.afinacion != 0)
                    que += txt ("    Afinación ") + (capa.afinacion > 0 ? "+" : "") + juce::String (capa.afinacion);

                const auto donde = letrero (pista);
                g.setColour (color::fondo.withAlpha (0.88f));
                g.fillRoundedRectangle (donde, 5.0f);
                g.setColour (color::pistas[pista]);
                g.drawRoundedRectangle (donde, 5.0f, 1.0f);
                g.setColour (color::texto);
                g.setFont (letra (12.0f, true));
                g.drawText (que, donde, juce::Justification::centred);
            }
    }

    // Mientras suena solo repinta la columna que se apaga y la que se prende.
    void moverLuz (int ahora)
    {
        for (const int paso : { std::exchange (luz, ahora), ahora })
            if (const int columna = paso - primerPaso(); columna >= 0 && columna < pasosVisibles())
                repaint (tira (columna));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (alTocar != nullptr)
            alTocar();

        pintando = false;
        int pista = 0, columna = 0;

        if (! encontrar (e.getPosition(), pista, columna))
            return;

        if (ocho.capaDePista (pista).de >= 0)
        {
            if (alPicarCapa != nullptr)
                alPicarCapa (pista, letrero (pista).toNearestInt());

            return;
        }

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

        if (rueda.deltaY == 0.0f || ! encontrar (e.getPosition(), pista, columna) || ocho.capaDePista (pista).de >= 0)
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

    // Dice de quién es capa, al centro de su fila.
    juce::Rectangle<float> letrero (int pista) const
    {
        return juce::Rectangle<float> (290.0f, 20.0f).withCentre ({ (float) getWidth() * 0.5f, ((float) pista + 0.5f) * (float) filaAlto });
    }

    // Todo lo que pinta una columna, con el borde de la luz.
    juce::Rectangle<int> tira (int columna) const
    {
        return celda (0, columna).getUnion (celda (numPistas - 1, columna)).expanded (2.0f).getSmallestIntegerContainer();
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

        if (patron.leerCapa (pista).de < 0 && patron.leer (pista, paso).prendido != prendido)
        {
            motor::Paso nuevo;
            nuevo.prendido = prendido;
            patron.escribir (pista, paso, nuevo);
        }
    }

    void pintarPaso (juce::Graphics& g, const motor::Paso& paso, int pista, int columna, bool suena, bool esCapa) const
    {
        const auto area = celda (pista, columna);
        const auto tono = color::pistas[pista];
        g.setColour ((columna / 4) % 2 == 0 ? color::huecoClaro : color::hueco);
        g.fillRoundedRectangle (area, 4.0f);

        if (! paso.prendido)
            return;

        // El color sube con la fuerza; la probabilidad lo deslava.
        const float fuerza = (float) paso.fuerza / 100.0f;
        const float solidez = (0.45f + 0.55f * (float) paso.probabilidad / 100.0f) * (esCapa ? 0.6f : 1.0f);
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

        if (paso.probabilidad < 100 && ! esCapa)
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
    int luz = -1;       // el paso que se ve iluminado
};
}

//==============================================================================
class Interfaz final : public juce::Component,
                       private juce::Timer
{
    using Estado = juce::AudioProcessorValueTreeState;

public:
    explicit Interfaz (OchoProcessor& o)
        : ocho (o), cuadricula (o), panel (o), panelDeCapa (o), panelDeLibrerias (o), panelDeAudio (o),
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
        nuevo.setTooltip (txt ("Inventa otro ritmo del género escogido. Cambia todas las pistas sin candado"));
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
            decir (ocho.deshacer());    // quita el mensaje de lo que se acaba de regresar
            ponerAlDia();
        };
        addAndMakeVisible (deshacer);

        biblioteca.setButtonText ("Biblioteca");
        biblioteca.setTooltip (txt ("Guarda este patrón o carga uno que ya guardaste"));
        biblioteca.onClick = [this] { menuDeBiblioteca(); };
        addAndMakeVisible (biblioteca);

        librerias.setComponentID ("librerias");
        librerias.onClick = [this]
        {
            if (panelDeLibrerias.isVisible())
                panelDeLibrerias.setVisible (false);
            else
                abrirLibrerias();
        };
        addAndMakeVisible (librerias);

        otrosSonidos.setButtonText ("Nuevos sonidos");
        otrosSonidos.setTooltip (txt ("Le pone sonidos al azar a las pistas sin candado, solo de las librerías que escogiste"));
        otrosSonidos.setColour (juce::TextButton::buttonColourId, Colour { 0xff7c5cff });
        otrosSonidos.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        otrosSonidos.onClick = [this] { pedirNuevosSonidos(); };
        addAndMakeVisible (otrosSonidos);

        grabar.setButtonText ("Grabar");
        grabar.setTooltip (txt ("Lo que toques en los pads cae en la cuadrícula, y cada vuelta se suma"));
        grabar.setColour (juce::TextButton::buttonOnColourId, Colour { 0xffff5c5c });
        grabar.onClick = [this]
        {
            aprenderPad (-1);
            ocho.grabar (! ocho.estaGrabando());
            decir (ocho.estaGrabando() ? txt ("Grabando: dale Play en FL y toca los pads. Cada vuelta se suma y Deshacer quita lo último de una pista.")
                                       : juce::String());
        };
        addAndMakeVisible (grabar);

        pads.setButtonText ("Pads");
        pads.setTooltip (txt ("Escoge qué pad de tu controlador toca cada pista"));
        pads.onClick = [this]
        {
            const bool asignando = esperaPad >= 0;
            aprenderPad (asignando ? -1 : 0, true);

            if (asignando)
                decir (txt ("Listo. Las pistas que faltaron se quedan con el pad que tenían."));
        };
        addAndMakeVisible (pads);

        audio.setButtonText ("Audio");
        audio.setComponentID ("audio");
        audio.setTooltip (txt ("Convierte el patrón en audio para arrastrarlo al playlist"));
        audio.onClick = [this]
        {
            if (panelDeAudio.isVisible())
            {
                panelDeAudio.setVisible (false);
                return;
            }

            panel.setVisible (false);
            panelDeCapa.setVisible (false);
            guardarPatron.setVisible (false);
            panelDeLibrerias.setVisible (false);
            panelDeAudio.abrir();
        };
        addAndMakeVisible (audio);

        perilla (complicado, "complicado", enlaceComplicado, Colour { 0xff7c5cff });     // del color de Nuevo ritmo
        complicado.setComponentID ("complicado");
        complicado.setDoubleClickReturnValue (true, 50.0);
        complicado.setTooltip (txt ("Qué tan complicado sale el Nuevo ritmo: de muy sencillo a súper complicado. En 50 sale como lo trae el género"));
        complicado.onValueChange = [this]
        {
            if (! complicado.isMouseOverOrDragging())       // la movió FL o se abrió otro proyecto
                return;

            const int cuanto = juce::roundToInt (complicado.getValue());
            decir (txt ("Nuevo ritmo sale ") + txt (cuanto < 20 ? "muy sencillo" : cuanto < 40 ? "sencillo" : cuanto <= 60 ? "normal"
                                                   : cuanto <= 80 ? "complicado" : "súper complicado") + txt (". Pícalo para oírlo."));
        };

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
            fila.nombre.setTooltip (txt ("Doble clic: cambiar nombre. Clic derecho: instrumento, capa, nota y pad"));
            fila.nombre.onTextChange = [this, i] { ocho.cambiarNombre (i, filas[(size_t) i].nombre.getText()); };
            fila.nombre.alClicDerecho = [this, i] { menuDePista (i); };
            addAndMakeVisible (fila.nombre);

            toquesVistos[(size_t) i] = ocho.toques[(size_t) i];
            fila.dibujo.tono = color::pistas[i];
            fila.dibujo.setComponentID ("dibujo" + juce::String (i + 1));
            fila.dibujo.setTooltip (txt ("Cambiar el instrumento de la pista o hacerla capa de otra"));
            fila.dibujo.onClick = [this, i] { menuDeInstrumentos (i); };
            addAndMakeVisible (fila.dibujo);

            fila.sonido.onClick = [this, i] { menuDeSonidos (i); };
            addAndMakeVisible (fila.sonido);

            fila.antes.setComponentID ("antes" + juce::String (i + 1));
            fila.antes.setTooltip ("Sonido anterior");
            fila.antes.onClick = [this, i] { cambiarSonido (i, -1); };
            addAndMakeVisible (fila.antes);

            fila.despues.setComponentID ("despues" + juce::String (i + 1));
            fila.despues.setTooltip ("Sonido siguiente");
            fila.despues.onClick = [this, i] { cambiarSonido (i, 1); };
            addAndMakeVisible (fila.despues);

            fila.candado.setComponentID ("candado" + juce::String (i + 1));
            fila.candado.setTooltip (txt ("Candado: Nuevo ritmo, el género y Nuevos sonidos no tocan esta pista"));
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

            fila.mixer.setComponentID ("mixer" + juce::String (i + 1));
            fila.mixer.onClick = [this, i] { menuDelMixer (i); };
            addAndMakeVisible (fila.mixer);
        }

        cuadricula.alPicarCapa = [this] (int pista, juce::Rectangle<int> donde) { abrirCapa (pista, donde); };
        panelDeCapa.alQuitar = [this] (int pista) { decir (ocho.ponerCapa (pista, -1)); };
        cuadricula.alTocar = [this] { panel.setVisible (false); panelDeCapa.setVisible (false); guardarPatron.setVisible (false); panelDeLibrerias.setVisible (false); panelDeAudio.setVisible (false); };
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
        addChildComponent (panelDeCapa);
        addChildComponent (guardarPatron);
        addChildComponent (panelDeLibrerias);
        addChildComponent (panelDeAudio);
        panelDeLibrerias.alPedirSonidos = [this] { pedirNuevosSonidos(); };
        panelDeLibrerias.alEscoger = [this]
        {
            for (int i = 0; i < numPistas; ++i)
                if (ocho.sonidoDePista (i).nombre.isNotEmpty())
                    return;

            decir (txt ("Pica Nuevos sonidos para ponerle sonido a tus pistas."));
        };
        panelDeLibrerias.alTerminar = [this]
        {
            if (ocho.ponerAlAbrir.exchange (false))
                pedirNuevosSonidos();
            else
                decir (txt ("Listo. Prueba sonidos con las flechas o con Nuevos sonidos. El número de la derecha es el canal del Mixer de cada pista."));
        };
        panelDeLibrerias.alPicarOtro = [this] (juce::Component& boton) { menuDeOtro (boton); };
        guardarPatron.alGuardar = [this] (const juce::String& nombre) { decir (ocho.guardarEnBiblioteca (nombre)); };

        setSize (ancho, alto);
        ponerAlDia();
        ocho.padSuelto = false;
        startTimerHz (30);

        // FL cierra esta ventana al abrir la de Omnisphere: al volver, que siga en los pasos.
        if (ocho.listaEnDuda())
        {
            abrirPasos (txt (seCorto));
        }
        else if (ocho.faltaAbrirLista() || ocho.esperaLectura() || ocho.ponerAlAbrir)
        {
            if (ocho.omnisphereLeyoLaLista())
                panelDeLibrerias.yaQuedo();
            else
                abrirPasos();
        }
        else if (ocho.estaVacio())
        {
            abrirLibrerias();
        }
    }

    ~Interfaz() override
    {
        stopTimer();
        ocho.aprendiendo = false;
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
        titulo (g, txt ("PATRÓN"), 160, 316);
        titulo (g, "COMPASES", 512, 108);
        titulo (g, txt ("GÉNERO"), 656, 110);
        titulo (g, "COMPLICADO", 882, 86);
        titulo (g, "HUMANO", 1032, 70);
        titulo (g, "MODO", 1112, 184);
        g.drawText ("SWING", 1099, 82, 60, 18, juce::Justification::centred);
        g.drawText (txt ("DINÁMICA"), 1158, 82, 94, 18, juce::Justification::centred);
        g.drawText ("MIXER", 1254, 82, 48, 18, juce::Justification::centred);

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
        g.drawText (mensaje.isEmpty() ? txt ("Clic: prende o apaga.   Arrastrar: pinta.   Rueda: fuerza.   Clic derecho: fuerza, probabilidad y redoble.   Clic en el dibujo: cambia el instrumento.")
                                      : mensaje,
                    18, pieY + 46, ancho - 36, 24, juce::Justification::centredLeft);
    }

    void resized() override
    {
        for (int i = 0; i < OchoProcessor::numPatrones; ++i)
            patrones[(size_t) i].setBounds (160 + i * 40, 26, 36, 34);

        for (int i = 0; i < 3; ++i)
            compases[(size_t) i].setBounds (512 + i * 37, 26, 34, 34);

        genero.setBounds (656, 26, 110, 34);
        nuevo.setBounds (774, 26, 110, 34);
        complicado.setBounds (902, 22, 46, 46);
        fill.setBounds (968, 26, 56, 34);
        humano.setBounds (1044, 22, 46, 46);
        librerias.setBounds (12, pieY + 10, 256, 30);
        otrosSonidos.setBounds (276, pieY + 10, 132, 30);
        grabar.setBounds (432, pieY + 10, 92, 30);
        pads.setBounds (532, pieY + 10, 76, 30);
        audio.setBounds (632, pieY + 10, 92, 30);
        panelDeAudio.setTopLeftPosition ((ancho - panelDeAudio.getWidth()) / 2, 86);
        biblioteca.setBounds (918, pieY + 10, 118, 30);
        guardarPatron.setTopLeftPosition (918 + 118 - guardarPatron.getWidth(), pieY + 4 - guardarPatron.getHeight());
        deshacer.setBounds (1048, pieY + 10, 118, 30);
        borrar.setBounds (1178, pieY + 10, 118, 30);
        modo[0].setBounds (1112, 26, 88, 34);
        modo[1].setBounds (1206, 26, 90, 34);
        paginas[0].setBounds (24, 80, 62, 22);
        paginas[1].setBounds (92, 80, 62, 22);

        for (int i = 0; i < numPistas; ++i)
        {
            auto& fila = filas[(size_t) i];
            const int y = rejillaY + i * filaAlto;
            fila.dibujo.setBounds (23, y + 9, 35, 35);
            acomodarNombre (i);
            fila.sonido.setBounds (65, y + 28, 113, 17);
            fila.antes.setBounds (181, y + 14, 19, 25);
            fila.despues.setBounds (202, y + 14, 19, 25);
            fila.candado.setBounds (225, y + 14, 24, 25);
            fila.mute.setBounds (250, y + 14, 28, 25);
            fila.swing.setBounds (1108, y + 5, 43, 43);
            fila.dinamica.setBounds (1158, y + 13, 94, 27);
            fila.mixer.setBounds (1260, y + 13, 36, 27);
        }

        cuadricula.setBounds (rejillaX, rejillaY, rejillaAncho, numPistas * filaAlto);
    }

private:
    struct Fila
    {
        NombreDePista nombre;
        BotonDeDibujo dibujo;
        BotonDeSonido sonido;
        BotonDeFlecha antes { false }, despues { true };
        BotonCandado candado;
        juce::TextButton mute;
        juce::Slider swing;
        juce::ComboBox dinamica;
        juce::TextButton mixer;
        std::unique_ptr<Estado::ButtonAttachment> enlaceMute;
        std::unique_ptr<Estado::SliderAttachment> enlaceSwing;
        std::unique_ptr<Estado::ComboBoxAttachment> enlaceDinamica;
    };

    // Sin sonido que decir abajo, el nombre va al centro de su fila.
    void acomodarNombre (int pista)
    {
        auto& fila = filas[(size_t) pista];
        fila.nombre.setBounds (60, rejillaY + pista * filaAlto + (fila.sonido.texto.isEmpty() ? 14 : 6), 118, 24);
    }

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
        atenderPads();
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
            cuadricula.moverLuz (paso);
        }

        // En cuanto Omnisphere la abre sigue solo, sin esperar a que lo diga.
        if (++cuadros % 30 == 0 && (ocho.faltaAbrirLista() || panelDeLibrerias.enLosPasos()) && ocho.omnisphereLeyoLaLista())
            panelDeLibrerias.yaQuedo();

        if (ocho.listaEnDuda() && ! panelDeLibrerias.enLosPasos())
            abrirPasos (txt (seCorto));

        fill.setToggleState (ocho.pedirFill || ocho.fillPendiente, juce::dontSendNotification);

        // Los canales del Mixer aparecen y cambian de nombre sin avisar.
        if (cuadros % 15 == 0 && panelDeAudio.isVisible() && ! panelDeAudio.isMouseButtonDown())
            panelDeAudio.actualizar();

        if (mensaje.isNotEmpty() && esperaPad < 0 && juce::Time::getMillisecondCounter() - horaDelMensaje > 12000)
        {
            mensaje.clear();
            repaint();
        }
    }

    // Espera a que toque el pad de esta pista y, si van de corrido, el de las que siguen.
    // -1 = ya no espera ninguno.
    void aprenderPad (int pista, bool deCorrido = false)
    {
        esperaPad = pista;
        padsDeCorrido = deCorrido;
        ocho.padTocado = -1;
        ocho.aprendiendo = pista >= 0;
        pads.setToggleState (pista >= 0, juce::dontSendNotification);

        if (pista >= 0)
            decir ("Toca el pad de " + ocho.nombreDePista (pista) + (deCorrido ? " (" + juce::String (pista + 1) + " de " + juce::String (numPistas) + ")" : juce::String())
                   + txt (". Si no responde, escoge este plugin en el Channel Rack de FL."));
    }

    void atenderPads()
    {
        const int nota = ocho.padTocado.exchange (-1);

        if (nota >= 0 && esperaPad >= 0)
            ponerPad (nota);

        if (ocho.padSuelto.exchange (false) && esperaPad < 0)
            decir (txt ("Ese pad no es de ninguna pista. En tu MPK deja apretado PROG SELECT, toca el pad 1 y que se vean en rojo. O pica Pads y asígnalos."));

        // Prende el dibujo de la pista que se toca y el de la que espera su pad.
        for (int i = 0; i < numPistas; ++i)
        {
            auto& dibujo = filas[(size_t) i].dibujo;
            const int toques = ocho.toques[(size_t) i];
            const float brillo = toques != toquesVistos[(size_t) i] ? 1.0f
                               : i == esperaPad ? (juce::Time::getMillisecondCounter() / 350 % 2 == 0 ? 0.8f : 0.0f)
                               : juce::jmax (0.0f, dibujo.brillo - 0.15f);
            toquesVistos[(size_t) i] = toques;

            if (! juce::exactlyEqual (brillo, dibujo.brillo))
            {
                dibujo.brillo = brillo;
                dibujo.repaint();
            }
        }
    }

    void ponerPad (int nota)
    {
        const int pista = esperaPad;

        if (padsDeCorrido)
            for (int i = 0; i < pista; ++i)
                if (ocho.padDePista (i) == nota)
                {
                    decir (txt ("Ese pad ya es de ") + ocho.nombreDePista (i) + ". Toca otro para " + ocho.nombreDePista (pista) + ".");
                    return;
                }

        const int otra = ocho.asignarPad (pista, nota);

        if (padsDeCorrido && pista + 1 < numPistas)
        {
            aprenderPad (pista + 1, true);
            return;
        }

        const bool todos = padsDeCorrido;
        aprenderPad (-1);
        decir (todos ? txt ("Listo, cada pista tiene su pad. Pica Grabar, dale Play en FL y toca.")
                     : "Listo, ese pad toca " + ocho.nombreDePista (pista) + "."
                           + (otra >= 0 ? " " + ocho.nombreDePista (otra) + txt (" se quedó con el que tenía ") + ocho.nombreDePista (pista) + "."
                                        : juce::String()));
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

        if (sonando == seccionVista || cuadricula.estaPintando() || panel.isVisible() || panelDeCapa.isVisible() || guardarPatron.isVisible() || menuAbierto)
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
        const auto elegidas = ocho.libreriasElegidas();
        const bool llama = elegidas.isEmpty() || ocho.faltaAbrirLista();
        librerias.setButtonText (elegidas.isEmpty()       ? txt ("Escoge tus librerías")
                                 : ocho.faltaAbrirLista() ? juce::String ("Falta un paso en Omnisphere")
                                 : elegidas.size() == 1   ? txt ("Librería: ") + elegidas[0]
                                                          : txt ("Librerías: ") + juce::String (elegidas.size()) + " escogidas");
        librerias.setColour (juce::TextButton::textColourOffId, llama ? color::acento : color::texto);
        librerias.setTooltip (elegidas.isEmpty() ? txt ("De qué librerías de Omnisphere salen los sonidos") : elegidas.joinIntoString (", "));
        grabar.setToggleState (ocho.estaGrabando(), juce::dontSendNotification);
        deshacer.setEnabled (ocho.hayDeshacer());
        deshacer.setAlpha (ocho.hayDeshacer() ? 1.0f : 0.4f);
        const bool conMixer = ocho.puedeCambiarSalidas();

        for (int i = 0; i < numPistas; ++i)
        {
            auto& fila = filas[(size_t) i];
            fila.candado.setToggleState (ocho.pistaCerrada (i), juce::dontSendNotification);
            fila.dibujo.tipo = ocho.tipoDePista (i);

            const auto sonido = ocho.sonidoDePista (i);
            const bool tiene = ocho.haySonidos (i);
            fila.sonido.poner (sonido.nombre.isNotEmpty() ? sonido.corto() : ocho.tieneSonidos (i) ? txt ("Escoger sonido") : juce::String());
            acomodarNombre (i);
            fila.sonido.setTooltip (sonido.nombre.isNotEmpty() ? sonido.corto() + " (" + ocho.libreriaDe (sonido) + ")" : juce::String());
            fila.antes.setAlpha (tiene ? 1.0f : 0.45f);
            fila.despues.setAlpha (tiene ? 1.0f : 0.45f);
            fila.mixer.setButtonText (ocho.sabeSuCanal() ? juce::String (ocho.canalDelMixer (ocho.salidaDePista (i))) : txt ("–"));
            fila.mixer.setTooltip (ocho.sabeSuCanal() ? "Canal del Mixer por el que sale la pista" : "Sale por el canal del Mixer donde pongas Omnisphere");
            fila.mixer.setAlpha (conMixer ? 1.0f : 0.45f);

            if (! fila.nombre.isBeingEdited())
                fila.nombre.setText (ocho.nombreDePista (i), juce::dontSendNotification);
        }

        panelDeAudio.actualizar();
        panelDeCapa.actualizar();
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
            else                  decir (ocho.deshacer());
        });
    }

    void menuDePista (int pista)
    {
        juce::PopupMenu menu, tipos, notas, capas;
        ponerCapas (capas, pista);
        ponerInstrumentos (tipos, pista);

        // FL le dice C5 a la nota 60.
        for (int nota = 24; nota <= 84; ++nota)
            notas.addItem (200 + nota, juce::MidiMessage::getMidiNoteName (nota, true, true, 5), true, nota == ocho.notaDePista (pista));

        menu.addSubMenu ("Instrumento", tipos);
        menu.addSubMenu ("Capa de", capas);
        menu.addSubMenu ("Nota que manda", notas);
        menu.addItem (101, "Asignar su pad");
        menu.addItem (100, "Cambiar nombre");
        mostrar (menu, filas[(size_t) pista].nombre, [this, pista] (int opcion)
        {
            if (opcion == 100)
            {
                filas[(size_t) pista].nombre.showEditor();
            }
            else if (opcion == 101)
            {
                aprenderPad (pista);
            }
            else if (opcion >= sinCapa)
            {
                escogerCapa (pista, opcion - sinCapa - 1);
            }
            else if (opcion >= 200)
            {
                ocho.cambiarNota (pista, opcion - 200);
            }
            else
            {
                cambiarInstrumento (pista, (motor::Tipo) (opcion - 1));
            }
        });
    }

    void ponerInstrumentos (juce::PopupMenu& menu, int pista) const
    {
        for (const auto tipo : instrumentos)
            menu.addItem ((int) tipo + 1, OchoProcessor::nombresDeTipos()[(int) tipo], true, tipo == ocho.tipoDePista (pista),
                          dibujos::icono (tipo, color::pistas[pista]));
    }

    void menuDeInstrumentos (int pista)
    {
        juce::PopupMenu menu, capas;
        ponerInstrumentos (menu, pista);
        ponerCapas (capas, pista);
        menu.addSeparator();
        menu.addSubMenu ("Capa de", capas);
        mostrar (menu, filas[(size_t) pista].dibujo, [this, pista] (int opcion)
        {
            if (opcion >= sinCapa)
                escogerCapa (pista, opcion - sinCapa - 1);
            else
                cambiarInstrumento (pista, (motor::Tipo) (opcion - 1));
        });
    }

    // Las pistas a las que puede acompañar en este patrón.
    void ponerCapas (juce::PopupMenu& menu, int pista) const
    {
        const int de = ocho.capaDePista (pista).de;
        menu.addItem (sinCapa, "Ninguna", true, de < 0);
        menu.addSeparator();

        for (int i = 0; i < numPistas; ++i)
            if (i != pista)
                menu.addItem (sinCapa + 1 + i, juce::String (i + 1) + "  " + ocho.nombreDePista (i), ocho.puedeSerCapa (pista, i), i == de);
    }

    void escogerCapa (int pista, int de)
    {
        const auto que = ocho.ponerCapa (pista, de);

        if (que.isNotEmpty())
            decir (que);

        ponerAlDia();

        if (ocho.capaDePista (pista).de >= 0)
        {
            abrirCapa (pista, { rejillaAncho / 2, pista * filaAlto + 16, 1, 20 });
            ocho.oirCapa (pista);
        }
    }

    void abrirCapa (int pista, juce::Rectangle<int> donde)
    {
        for (auto* otro : { (juce::Component*) &panel, (juce::Component*) &guardarPatron, (juce::Component*) &panelDeLibrerias, (juce::Component*) &panelDeAudio })
            otro->setVisible (false);

        donde += cuadricula.getPosition();
        const int abajo = donde.getBottom() + 14;
        panelDeCapa.setTopLeftPosition (donde.getCentreX() - panelDeCapa.getWidth() / 2,
                                        abajo + panelDeCapa.getHeight() < alto ? abajo : donde.getY() - panelDeCapa.getHeight() - 14);
        panelDeCapa.abrir (pista);
    }

    void cambiarInstrumento (int pista, motor::Tipo tipo)
    {
        if (tipo == ocho.tipoDePista (pista))
            return;

        ocho.ponerInstrumento (pista, tipo);
        const auto que = "Pista " + juce::String (pista + 1) + ": " + OchoProcessor::nombresDeTipos()[(int) tipo];

        // Los sonidos del instrumento nuevo no están en la lista que Omnisphere cargó.
        if (ocho.haySonidos (pista))                        decir (que + ". Escoge su sonido con las flechas.");
        else if (ocho.listaDeSonidos()->cuantos() == 0)     decir (que + ". Ponle su sonido en Omnisphere o con las flechas.");
        else if (ocho.tieneSonidos (pista))                 decir (que + txt (". Tus librerías no lo traen: escoge otra en Librerías."));
        else decir (que + txt (". Omnisphere todavía no trae sus sonidos: pica una de sus flechas y sigue los pasos."));

        panelDeLibrerias.actualizar();
    }

    // Las librerías que no traen sus instrumentos se usan en una pista de Otro.
    void menuDeOtro (juce::Component& boton)
    {
        const auto libreria = boton.getName();
        juce::PopupMenu menu;
        menu.addSectionHeader (txt ("¿En qué pista usas ") + libreria + "?");

        for (int i = 0; i < numPistas; ++i)
            menu.addItem (i + 1, juce::String (i + 1) + "  " + ocho.nombreDePista (i));

        mostrar (menu, boton, [this, libreria] (int opcion)
        {
            auto elegidas = ocho.libreriasElegidas();
            elegidas.addIfNotAlreadyThere (libreria);
            ocho.elegirLibrerias (elegidas);
            cambiarInstrumento (opcion - 1, motor::Tipo::otro);
        });
    }

    void abrirLibrerias (const juce::String& motivo = {})
    {
        panel.setVisible (false);
        panelDeCapa.setVisible (false);
        guardarPatron.setVisible (false);
        panelDeAudio.setVisible (false);
        panelDeLibrerias.abrir (motivo);
    }

    void abrirPasos (const juce::String& motivo = {})
    {
        panel.setVisible (false);
        panelDeCapa.setVisible (false);
        guardarPatron.setVisible (false);
        panelDeAudio.setVisible (false);
        panelDeLibrerias.abrirPasos (motivo);
    }

    void pedirNuevosSonidos()
    {
        if (ocho.libreriasElegidas().isEmpty())
        {
            abrirLibrerias();
        }
        else if (ocho.faltanLosPasos())
        {
            abrirPasos();
            ocho.ponerAlAbrir = panelDeLibrerias.enLosPasos();
        }
        else
        {
            panelDeLibrerias.setVisible (false);
            decir (ocho.nuevosSonidos (juce::Random::getSystemRandom()));
        }
    }

    // Si todavía no puede escoger el sonido de esa pista, le enseña qué falta.
    bool faltanSonidos (int pista)
    {
        const auto falta = ocho.loQueFalta (pista).joinIntoString (", ");

        if (ocho.libreriasElegidas().isEmpty())
            abrirLibrerias();
        else if (ocho.faltaAbrirLista() || ocho.listaDeSonidos()->cuantos() == 0)
            abrirPasos();
        else if (! ocho.haySonidos (pista) && falta.isNotEmpty())
            abrirPasos (txt ("En esta rola Omnisphere todavía no trae los sonidos de ") + falta + ".");
        else
            return false;

        return true;
    }

    void cambiarSonido (int pista, int saltos)
    {
        if (! faltanSonidos (pista))
            decir (ocho.cambiarSonido (pista, saltos));
    }

    // Los canales a los que puede ir, con las pistas que ya salen por cada uno.
    void menuDelMixer (int pista)
    {
        if (! ocho.puedeCambiarSalidas())
        {
            abrirPasos (txt ("Así puede mandar cada pista a su canal del Mixer."));
            return;
        }

        juce::PopupMenu menu, desde;
        menu.addSectionHeader (ocho.sabeSuCanal() ? "Canal del Mixer para " + ocho.nombreDePista (pista)
                                                  : juce::String ("Todas salen juntas, por el canal de Omnisphere"));

        for (int s = 0; s < sonidos::Lista::numSalidas && ocho.sabeSuCanal(); ++s)
        {
            juce::StringArray quienes;

            for (int i = 0; i < numPistas; ++i)
                if (ocho.salidaDePista (i) == s)
                    quienes.add (ocho.nombreDePista (i));

            menu.addItem (s + 1, juce::String (ocho.canalDelMixer (s)) + (quienes.isEmpty() ? juce::String() : "   " + quienes.joinIntoString (", ")),
                          true, s == ocho.salidaDePista (pista));
        }

        for (int canal = 1; canal <= 100; ++canal)
        {
            desde.addItem (200 + canal, juce::String (canal), true, ocho.sabeSuCanal() && canal == ocho.canalDelMixer (0));

            if (canal % 20 == 0 && canal < 100)
                desde.addColumnBreak();
        }

        if (ocho.sabeSuCanal())
        {
            menu.addSeparator();
            menu.addItem (100, "Cada pista en su propio canal");
        }

        menu.addSubMenu (txt ("Omnisphere está en el canal"), desde);
        mostrar (menu, filas[(size_t) pista].mixer, [this, pista] (int opcion)
        {
            if (opcion > 200)       ocho.ponerCanalDeOmnisphere (opcion - 200);
            else if (opcion == 100) decir (ocho.repartirEnElMixer());
            else                    decir (ocho.mandarAlMixer (pista, opcion - 1));
        });
    }

    void menuDeSonidos (int pista)
    {
        if (faltanSonidos (pista))
            return;

        if (! ocho.haySonidos (pista))
        {
            decir (ocho.cambiarSonido (pista, 1));      // dice por qué
            return;
        }

        const auto lista = ocho.listaDeSonidos();
        const auto elegidas = ocho.libreriasElegidas();
        const auto puesto = ocho.sonidoDePista (pista);
        const auto& suyos = lista->pistas[(size_t) pista];
        const bool porGrupos = ocho.tipoDePista (pista) == motor::Tipo::otro;
        juce::PopupMenu menu;

        for (const auto& libreria : elegidas)
        {
            juce::PopupMenu parte;
            std::map<int, juce::PopupMenu> grupos;      // voces, teclas, pads...

            for (size_t n = 0; n < suyos.size(); ++n)
                if (suyos[n].vieneEn (libreria))
                    (porGrupos ? grupos[suyos[n].orden] : parte).addItem ((int) n + 1, suyos[n].corto(), true, suyos[n].es (puesto));

            for (const auto& [grupo, dentro] : grupos)
                parte.addSubMenu (sonidos::gruposDeOtro()[grupo], dentro);

            if (parte.getNumItems() == 0)
                continue;

            if (elegidas.size() == 1)
            {
                menu = parte;
                break;
            }

            menu.addSubMenu (libreria, parte);
        }

        mostrar (menu, filas[(size_t) pista].sonido, [this, pista] (int opcion) { decir (ocho.escogerSonido (pista, opcion - 1)); });
    }

    OchoProcessor& ocho;
    Estilo estilo;
    std::array<BotonConMenu, OchoProcessor::numPatrones> patrones;
    std::array<juce::TextButton, 3> compases;
    std::array<juce::TextButton, 2> paginas, modo;
    juce::TextButton genero, nuevo, fill, borrar, deshacer, biblioteca, librerias, otrosSonidos, grabar, pads, audio;
    juce::Slider humano, complicado;
    std::unique_ptr<Estado::SliderAttachment> enlaceHumano, enlaceComplicado;
    std::array<Fila, numPistas> filas;
    Cuadricula cuadricula;
    PanelDePaso panel;
    PanelDeCapa panelDeCapa;
    static constexpr int sinCapa = 300;     // en los menús: Ninguna, y luego las 8 pistas
    PanelDeGuardar guardarPatron;
    PanelDeLibrerias panelDeLibrerias;
    PanelDeAudio panelDeAudio;
    juce::ParameterAttachment enlacePatron, enlaceModo;
    juce::TooltipWindow ayudas { this, 700 };
    juce::String mensaje;
    juce::uint32 horaDelMensaje = 0;
    int cambiosVistos = -1, pasoVisto = -1, sonandoVisto = -1, elegidoVisto = -1, seccionVista = -1;
    bool menuAbierto = false;
    int esperaPad = -1;             // la pista a la que se le va a poner pad
    int cuadros = 0;
    bool padsDeCorrido = false;
    std::array<int, numPistas> toquesVistos {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Interfaz)
};

//==============================================================================
OchoEditor::OchoEditor (OchoProcessor& procesador)
    : AudioProcessorEditor (procesador), interfaz (std::make_unique<Interfaz> (procesador))
{
    setOpaque (true);
    addAndMakeVisible (*interfaz);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) ancho / alto);
    setResizeLimits (ancho * 6 / 10, alto * 6 / 10, ancho * 2, alto * 2);
    setSize (ancho, alto);
}

OchoEditor::~OchoEditor() = default;

// JUCE dibuja las ventanas con la tarjeta de video (Direct2D) y en FL a veces la nuestra se
// quedaba transparente. El 0 es el dibujo por software, que no depende de ella.
void OchoEditor::parentHierarchyChanged()
{
    if (auto* ventana = getPeer())
        ventana->setCurrentRenderingEngine (0);
}

void OchoEditor::paint (juce::Graphics& g)
{
    g.fillAll (color::fondo);
}

void OchoEditor::resized()
{
    interfaz->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) ancho,
                                                          (float) getHeight() / (float) alto));
}
