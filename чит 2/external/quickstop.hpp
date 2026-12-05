#pragma once

#include "engine.hpp"
#include "client.hpp"

class c_quickstop
{
public:
	c_quickstop() = default;
	~c_quickstop() = default;

	void run();
};

inline auto g_quickstop = std::make_unique<c_quickstop>();
