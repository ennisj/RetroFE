#pragma once

#include "InputHandler.h"

class MouseButtonHandler : public InputHandler
{
public:
    MouseButtonHandler(Uint8 button);
    bool update(SDL_Event &e);
    bool pressed();
    Uint8 button() const { return button_; }
    void reset();
	void updateKeystate() {};

private:
    Uint8 button_;
    bool pressed_;
};

