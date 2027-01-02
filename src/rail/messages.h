#pragma once
#include "dispatcher.h"
#include "frame.h"

namespace rail {
bool directed(Message type);
bool validMessage(const Frame& f);
bool packRequest(const OperatorRequest& request, Frame& frame);
bool unpackRequest(const Frame& frame, const Config& station, Address dispatcher,
                   OperatorRequest& out);
}
