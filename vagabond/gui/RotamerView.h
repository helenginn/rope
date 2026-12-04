//
// Created by romain on 24/04/2026.
//

#ifndef __vagabond__RotamerView__
#define __vagabond__RotamerView__
#include "Display.h"
#include <vagabond/gui/elements/DragResponder.h>

#include "GuiBalls.h"
#include "elements/Line.h"
#include <vagabond/gui/elements/Parallelepiped.h>
#include "MatrixPlot.h"

class Model;
class Instance;
class Slider;
class RotamerModifier;
class RotamerView : public Display, public DragResponder, public Responder<GuiBalls>
{
public:
    RotamerView(Scene *prev, Instance *instMain, Instance *instSec, std::string mainChain, std::string secChain);
    virtual ~RotamerView();
    void setup();
    void viewModel();
    void rotaList();
    void setupSlider();
    void drawAxis();
    void drawChainAxis();
    virtual void buttonPressed(std::string tag, Button *button);
    virtual void finishedDragging(std::string tag, double x, double y);
    void setupCollision();

private:
    int _iterations{1};
    int _paths{50};
    int _timePoints{50};
    Instance *_instMain{};
    Instance *_instSec{};
    Slider *_rangeSlider = nullptr;
    Slider *_rangeSlider2 = nullptr;

    bool _first = true;

    double _min = -15;
    double _max = 15;
    double _step = 0.5;
    Model *_model = nullptr;
    Instance *_inst = nullptr;
    RotamerModifier *_modifier{};
    int _number{1};
    Parallelepiped *_para{};
    Line *_line = nullptr;
    Line *_line2 = nullptr;
    Line *_line3 = nullptr;
    Line *_line4 = nullptr;
    Line *_line5 = nullptr;
    Line *_line6 = nullptr;
    Line *_line7 = nullptr;
    bool _collision{false};
    MatrixPlot *_plot{};
};
#endif
