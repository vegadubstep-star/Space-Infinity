#pragma once
struct CpuTimes {double processMs,callerMs;};
CpuTimes coreCpuTimes() noexcept;
