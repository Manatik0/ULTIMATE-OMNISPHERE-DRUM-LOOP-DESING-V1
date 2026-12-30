#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Motor.h"

// El dibujo de cada instrumento, en un cuadro de 24 x 24.
namespace dibujos
{
struct Dibujo { juce::Path linea, relleno; };

inline Dibujo de (motor::Tipo tipo)
{
    using motor::Tipo;
    constexpr float pi = juce::MathConstants<float>::pi;
    Dibujo d;

    const auto raya = [&d] (float x1, float y1, float x2, float y2)
    {
        d.linea.startNewSubPath (x1, y1);
        d.linea.lineTo (x2, y2);
    };
    const auto aro = [&d] (float x, float y, float rx, float ry) { d.linea.addEllipse (x - rx, y - ry, rx * 2.0f, ry * 2.0f); };
    const auto punto = [&d] (float x, float y, float r) { d.relleno.addEllipse (x - r, y - r, r * 2.0f, r * 2.0f); };
    const auto tambor = [&] (float x, float y1, float y2, float rx, float ry)
    {
        aro (x, y1, rx, ry);
        raya (x - rx, y1, x - rx, y2);
        raya (x + rx, y1, x + rx, y2);
        d.linea.addCentredArc (x, y2, rx, ry, 0.0f, pi * 0.5f, pi * 1.5f, true);
    };
    const auto pie = [&] (float y)
    {
        raya (12.0f, y, 12.0f, 20.5f);
        raya (12.0f, 19.0f, 7.5f, 22.5f);
        raya (12.0f, 19.0f, 16.5f, 22.5f);
    };
    // Un platillo visto de lado; hacia -1 es el de arriba y hacia 1 el de abajo.
    const auto platillo = [&d] (float y, float hacia, float giro = 0.0f)
    {
        juce::Path p;
        p.startNewSubPath (0.8f, y);
        p.quadraticTo (6.5f, y + 2.6f * hacia, 9.0f, y + 3.0f * hacia);
        p.quadraticTo (9.4f, y + 5.4f * hacia, 12.0f, y + 5.4f * hacia);
        p.quadraticTo (14.6f, y + 5.4f * hacia, 15.0f, y + 3.0f * hacia);
        p.quadraticTo (17.5f, y + 2.6f * hacia, 23.2f, y);
        p.closeSubPath();
        d.relleno.addPath (p, juce::AffineTransform::rotation (giro, 12.0f, y));
    };

    switch (tipo)
    {
        case Tipo::kick:
            aro (12.0f, 11.5f, 9.0f, 9.0f);
            aro (12.0f, 11.5f, 6.0f, 6.0f);
            punto (12.0f, 11.5f, 2.2f);
            raya (6.0f, 18.5f, 4.0f, 22.0f);
            raya (18.0f, 18.5f, 20.0f, 22.0f);
            break;

        case Tipo::snare:
            tambor (12.0f, 11.5f, 17.5f, 9.0f, 3.0f);
            raya (8.0f, 14.4f, 8.0f, 20.0f);
            raya (12.0f, 14.6f, 12.0f, 20.4f);
            raya (16.0f, 14.4f, 16.0f, 20.0f);
            raya (4.0f, 2.5f, 13.0f, 10.5f);
            raya (20.0f, 2.5f, 11.0f, 10.5f);
            break;

        case Tipo::clap:
        {
            // Una mano abierta y el golpe.
            juce::Path dedos;
            const float dedo[4][4] = { { 7.6f, 12.0f, 6.4f, 5.6f }, { 10.2f, 11.0f, 9.8f, 3.2f },
                                       { 12.9f, 11.0f, 13.4f, 3.6f }, { 15.4f, 12.2f, 16.6f, 6.0f } };
            for (const auto& f : dedo)
            {
                dedos.startNewSubPath (f[0], f[1]);
                dedos.lineTo (f[2], f[3]);
            }
            dedos.startNewSubPath (15.0f, 17.0f);
            dedos.lineTo (19.4f, 12.6f);
            const juce::PathStrokeType gordo (2.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
            juce::Path mano;
            gordo.createStrokedPath (mano, dedos);
            d.relleno.addPath (mano);
            d.relleno.addRoundedRectangle (6.4f, 11.0f, 10.2f, 10.5f, 4.0f);
            d.relleno.setUsingNonZeroWinding (true);
            raya (2.6f, 4.0f, 4.0f, 6.4f);
            raya (1.6f, 9.6f, 3.9f, 10.2f);
            raya (20.4f, 3.6f, 19.2f, 5.8f);
            break;
        }

        case Tipo::hatCerrado:
            raya (12.0f, 1.2f, 12.0f, 4.0f);
            platillo (9.2f, -1.0f);
            platillo (10.6f, 1.0f);
            pie (15.5f);
            break;

        case Tipo::hatAbierto:
            raya (12.0f, 6.0f, 12.0f, 13.0f);
            platillo (6.6f, -1.0f, -0.2f);
            platillo (12.6f, 1.0f);
            pie (17.0f);
            break;

        case Tipo::tom:
            tambor (12.0f, 6.5f, 15.5f, 8.0f, 3.0f);
            raya (5.5f, 17.6f, 4.0f, 22.0f);
            raya (18.5f, 17.6f, 20.0f, 22.0f);
            raya (12.0f, 18.6f, 12.0f, 22.0f);
            raya (8.0f, 11.0f, 8.0f, 14.0f);
            raya (16.0f, 11.0f, 16.0f, 14.0f);
            break;

        case Tipo::crash:
            platillo (13.2f, -1.0f, -0.38f);
            pie (12.5f);
            raya (12.2f, 4.6f, 11.6f, 1.4f);
            raya (16.0f, 4.2f, 17.6f, 1.2f);
            raya (19.6f, 6.0f, 22.4f, 4.0f);
            break;

        case Tipo::ride:
            platillo (15.0f, -1.0f);
            pie (14.5f);
            raya (22.4f, 2.0f, 16.6f, 9.6f);
            punto (16.4f, 9.9f, 1.7f);
            break;

        case Tipo::percusion:
        {
            // Dos congas.
            const auto conga = [&] (float x, float y, float r)
            {
                aro (x, y, r, r * 0.38f);
                d.linea.startNewSubPath (x - r, y);
                d.linea.quadraticTo (x - r * 1.15f, y + 7.0f, x - r * 0.62f, 21.5f);
                d.linea.lineTo (x + r * 0.62f, 21.5f);
                d.linea.quadraticTo (x + r * 1.15f, y + 7.0f, x + r, y);
            };
            conga (7.0f, 4.6f, 4.4f);
            conga (17.2f, 8.0f, 4.2f);
            break;
        }

        case Tipo::shaker:
        {
            // Una maraca.
            juce::Path cabeza;
            cabeza.addEllipse (9.6f, 1.6f, 10.4f, 12.4f);
            d.linea.addPath (cabeza, juce::AffineTransform::rotation (0.72f, 14.8f, 7.8f));
            juce::Path mango;
            mango.startNewSubPath (10.4f, 12.6f);
            mango.lineTo (4.2f, 20.4f);
            juce::Path gordo;
            juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (gordo, mango);
            d.relleno.addPath (gordo);
            punto (13.4f, 6.4f, 1.1f);
            punto (17.0f, 5.6f, 1.1f);
            punto (15.6f, 9.4f, 1.1f);
            break;
        }

        case Tipo::bajo:
        {
            // Un bajo eléctrico, en diagonal.
            juce::Path cuerpo;
            cuerpo.addEllipse (2.0f, 12.6f, 9.2f, 9.2f);
            cuerpo.addEllipse (6.6f, 9.6f, 7.0f, 7.0f);
            d.relleno.addPath (cuerpo);
            d.relleno.setUsingNonZeroWinding (true);
            juce::Path mastil, trazo;
            mastil.startNewSubPath (11.0f, 13.0f);
            mastil.lineTo (20.0f, 4.0f);
            juce::PathStrokeType (1.9f).createStrokedPath (trazo, mastil);
            d.relleno.addPath (trazo);
            juce::Path clavijero;
            clavijero.addRoundedRectangle (17.9f, 1.9f, 4.4f, 3.4f, 1.0f);
            d.relleno.addPath (clavijero, juce::AffineTransform::rotation (-0.785f, 20.1f, 3.6f));
            break;
        }

        case Tipo::efecto:
            // Un rayo.
            d.relleno.startNewSubPath (13.6f, 1.6f);
            d.relleno.lineTo (4.6f, 13.4f);
            d.relleno.lineTo (10.8f, 13.4f);
            d.relleno.lineTo (9.2f, 22.4f);
            d.relleno.lineTo (19.4f, 9.6f);
            d.relleno.lineTo (12.8f, 9.6f);
            d.relleno.closeSubPath();
            break;

        case Tipo::otro:
            // Una nota.
            d.relleno.addEllipse (5.0f, 15.2f, 7.4f, 5.6f);
            raya (11.6f, 17.6f, 11.6f, 3.4f);
            d.linea.startNewSubPath (11.6f, 3.4f);
            d.linea.quadraticTo (13.0f, 7.2f, 17.8f, 9.0f);
            break;
    }

    return d;
}

inline void pintar (juce::Graphics& g, motor::Tipo tipo, juce::Rectangle<float> area, juce::Colour tono)
{
    const auto d = de (tipo);
    const float escala = juce::jmin (area.getWidth(), area.getHeight()) / 24.0f;
    const auto lugar = juce::AffineTransform::scale (escala).translated (area.getCentreX() - 12.0f * escala, area.getCentreY() - 12.0f * escala);
    g.setColour (tono);
    g.fillPath (d.relleno, lugar);
    g.strokePath (d.linea, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), lugar);
}

// Para los menús.
inline std::unique_ptr<juce::Drawable> icono (motor::Tipo tipo, juce::Colour tono)
{
    auto todo = std::make_unique<juce::DrawableComposite>();
    const auto d = de (tipo);
    juce::Path marco;       // para que todos midan lo mismo
    marco.addRectangle (0.0f, 0.0f, 24.0f, 24.0f);

    auto fondo = std::make_unique<juce::DrawablePath>();
    fondo->setPath (marco);
    fondo->setFill (juce::Colours::transparentBlack);
    todo->addChild (std::move (fondo));

    auto relleno = std::make_unique<juce::DrawablePath>();
    relleno->setPath (d.relleno);
    relleno->setFill (tono);
    todo->addChild (std::move (relleno));

    auto linea = std::make_unique<juce::DrawablePath>();
    linea->setPath (d.linea);
    linea->setFill (juce::Colours::transparentBlack);
    linea->setStrokeFill (tono);
    linea->setStrokeType (juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    todo->addChild (std::move (linea));
    todo->setContentArea ({ 0.0f, 0.0f, 24.0f, 24.0f });
    todo->resetBoundingBoxToContentArea();
    return todo;
}
}
