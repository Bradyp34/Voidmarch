#pragma once

class AVMState;

namespace VMConversionArt
{
    bool Visible(const AVMState& State);
    void Tick(AVMState& State,float Dt);
}
