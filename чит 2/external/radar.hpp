#pragma once

class c_radar
{
public:
	void run();
};

inline const auto g_radar = std::make_unique<c_radar>();
