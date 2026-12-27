/********************************************************************
*
* sysinfo.h
*
* Collects the configuration of the machine running the benchmark
* (CPU, cores/threads, RAM, OS, compiler) so it can be stored together
* with the results. Header-only; Windows and Linux.
*
********************************************************************/

#ifndef BENCH_SYSINFO_H
#define BENCH_SYSINFO_H

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

#ifdef _WIN32
  #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
  #define NOMINMAX
  #endif
  #include <windows.h>
  #include <vector>
  // windows.h defines macros that clash with names used elsewhere
  #undef CreateDirectory
  #undef DeleteFile
#else
  #include <sys/utsname.h>
  #include <unistd.h>
#endif

#if defined(_MSC_VER)
  #include <intrin.h>
#elif defined(__GNUC__) && (defined(__x86_64__) || defined(__i386__))
  #include <cpuid.h>
#endif

struct MachineInfo
{
    std::string computer;
    std::string cpu;
    int         cpuMHz = 0;          // nominal clock (0 = unknown)
    int         physicalCores = 0;
    int         logicalThreads = 0;
    double      ramGB = 0;
    std::string os;
    std::string compiler;
    std::string timestamp;
};

namespace sysinfo_detail
{

inline std::string Trim(std::string s)
{
    size_t a = s.find_first_not_of(" \t\r\n");
    size_t b = s.find_last_not_of(" \t\r\n");
    return (a == std::string::npos) ? "" : s.substr(a, b - a + 1);
}

inline std::string CpuBrand()
{
#if defined(_MSC_VER) || (defined(__GNUC__) && (defined(__x86_64__) || defined(__i386__)))
    unsigned int r[12] = {0};
  #if defined(_MSC_VER)
    int regs[4];
    __cpuid(regs, 0x80000000);
    if((unsigned)regs[0] < 0x80000004) return "";
    for(int i = 0; i < 3; ++i)
    {
        __cpuid(regs, 0x80000002 + i);
        for(int j = 0; j < 4; ++j) r[i * 4 + j] = (unsigned)regs[j];
    }
  #else
    if(__get_cpuid_max(0x80000000, nullptr) < 0x80000004) return "";
    for(unsigned i = 0; i < 3; ++i)
        __get_cpuid(0x80000002 + i, &r[i * 4], &r[i * 4 + 1], &r[i * 4 + 2], &r[i * 4 + 3]);
  #endif
    char buf[49] = {0};
    std::memcpy(buf, r, 48);
    return Trim(buf);
#else
    return "";
#endif
}

#ifdef _WIN32
inline std::string RegString(HKEY root, const char* key, const char* val)
{
    char buf[256] = {0};
    DWORD sz = sizeof(buf);
    if(RegGetValueA(root, key, val, RRF_RT_REG_SZ, nullptr, buf, &sz) == ERROR_SUCCESS)
        return buf;
    return "";
}
inline DWORD RegDword(HKEY root, const char* key, const char* val)
{
    DWORD v = 0, sz = sizeof(v);
    if(RegGetValueA(root, key, val, RRF_RT_REG_DWORD, nullptr, &v, &sz) == ERROR_SUCCESS)
        return v;
    return 0;
}
#endif

} // namespace sysinfo_detail

inline MachineInfo GetMachineInfo()
{
    using namespace sysinfo_detail;
    MachineInfo m;

    // ---- time
    std::time_t t = std::time(nullptr);
    char tb[64];
    std::strftime(tb, sizeof(tb), "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    m.timestamp = tb;

    m.cpu = CpuBrand();
    m.logicalThreads = (int)std::thread::hardware_concurrency();

#ifdef _WIN32
    // ---- computer name
    char name[MAX_COMPUTERNAME_LENGTH + 1] = {0};
    DWORD n = sizeof(name);
    if(GetComputerNameA(name, &n)) m.computer = name;

    // ---- CPU
    const char* cpuKey = "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";
    if(m.cpu.empty())
        m.cpu = Trim(RegString(HKEY_LOCAL_MACHINE, cpuKey, "ProcessorNameString"));
    m.cpuMHz = (int)RegDword(HKEY_LOCAL_MACHINE, cpuKey, "~MHz");

    DWORD len = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &len);
    if(len)
    {
        std::vector<char> buf(len);
        auto* p = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buf.data());
        if(GetLogicalProcessorInformationEx(RelationProcessorCore, p, &len))
        {
            int cores = 0, threads = 0;
            for(DWORD off = 0; off < len; )
            {
                auto* e = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buf.data() + off);
                if(e->Relationship == RelationProcessorCore)
                {
                    ++cores;
                    for(WORD g = 0; g < e->Processor.GroupCount; ++g)
                    {
                        KAFFINITY mask = e->Processor.GroupMask[g].Mask;
                        while(mask) { threads += (int)(mask & 1); mask >>= 1; }
                    }
                }
                off += e->Size;
            }
            m.physicalCores = cores;
            if(threads) m.logicalThreads = threads;
        }
    }

    // ---- RAM
    MEMORYSTATUSEX ms;
    ms.dwLength = sizeof(ms);
    if(GlobalMemoryStatusEx(&ms))
        m.ramGB = ms.ullTotalPhys / (1024.0 * 1024.0 * 1024.0);

    // ---- OS
    const char* osKey = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    std::string product = RegString(HKEY_LOCAL_MACHINE, osKey, "ProductName");
    std::string display = RegString(HKEY_LOCAL_MACHINE, osKey, "DisplayVersion");
    std::string build   = RegString(HKEY_LOCAL_MACHINE, osKey, "CurrentBuild");
    int buildNo = build.empty() ? 0 : std::atoi(build.c_str());
    // Windows 11 still reports "Windows 10" in ProductName
    if(buildNo >= 22000)
    {
        size_t pos = product.find("Windows 10");
        if(pos != std::string::npos) product.replace(pos, 10, "Windows 11");
    }
    SYSTEM_INFO si;
    GetNativeSystemInfo(&si);
    std::string arch = (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64) ? "64-bit"
                     : (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64) ? "ARM64" : "32-bit";
    m.os = product + (display.empty() ? "" : " " + display)
         + (build.empty() ? "" : " (build " + build + ")") + " " + arch;
#else
    char host[256] = {0};
    if(gethostname(host, sizeof(host)) == 0) m.computer = host;

    std::ifstream ci("/proc/cpuinfo");
    std::string line;
    int maxCore = -1;
    std::string seen;
    while(std::getline(ci, line))
    {
        auto val = [&]{ return Trim(line.substr(line.find(':') + 1)); };
        if(m.cpu.empty() && line.rfind("model name", 0) == 0) m.cpu = val();
        else if(m.cpuMHz == 0 && line.rfind("cpu MHz", 0) == 0) m.cpuMHz = (int)std::atof(val().c_str());
        else if(line.rfind("physical id", 0) == 0) seen = val();
        else if(line.rfind("core id", 0) == 0)
        {
            static std::string ids;
            std::string key = "|" + seen + ":" + val() + "|";
            if(ids.find(key) == std::string::npos) { ids += key; ++maxCore; }
        }
    }
    m.physicalCores = maxCore + 1;

    std::ifstream mi("/proc/meminfo");
    while(std::getline(mi, line))
        if(line.rfind("MemTotal", 0) == 0)
            m.ramGB = std::atof(Trim(line.substr(9)).c_str()) / (1024.0 * 1024.0);

    std::ifstream osr("/etc/os-release");
    while(std::getline(osr, line))
        if(line.rfind("PRETTY_NAME=", 0) == 0)
        {
            m.os = line.substr(12);
            if(!m.os.empty() && m.os.front() == '"') m.os = m.os.substr(1, m.os.size() - 2);
        }
    struct utsname u;
    if(uname(&u) == 0) m.os += std::string(" (kernel ") + u.release + ") " + u.machine;
#endif

    // ---- compiler
    std::ostringstream c;
#if defined(__clang__)
    c << "Clang " << __clang_major__ << "." << __clang_minor__ << "." << __clang_patchlevel__;
#elif defined(__GNUC__)
    c << "GCC " << __GNUC__ << "." << __GNUC_MINOR__ << "." << __GNUC_PATCHLEVEL__;
  #if defined(__MINGW64__)
    c << " (MinGW-w64)";
  #endif
#elif defined(_MSC_VER)
    c << "MSVC " << _MSC_VER;
#endif
#if defined(__OPTIMIZE__)
    c << ", optimized build";
#endif
    m.compiler = c.str();

    return m;
}

inline std::string CsvSafe(std::string s)
{
    for(char& ch : s) if(ch == ',' || ch == '"') ch = ' ';
    return s;
}

/* Text block describing the machine, for the report file / console */
inline std::string MachineInfoText(const MachineInfo& m, const std::string& library)
{
    std::ostringstream o;
    o << "Thoi gian       : " << m.timestamp << "\n"
      << "May tinh        : " << m.computer << "\n"
      << "CPU             : " << m.cpu;
    if(m.cpuMHz) o << " (" << (m.cpuMHz / 1000.0) << " GHz nominal)";
    o << "\n"
      << "Nhan/Luong      : " << m.physicalCores << " nhan, " << m.logicalThreads << " luong\n";
    o.setf(std::ios::fixed); o.precision(1);
    o << "RAM             : " << m.ramGB << " GB\n"
      << "He dieu hanh    : " << m.os << "\n"
      << "Trinh bien dich : " << m.compiler << "\n"
      << "Thu vien ma hoa : " << library << "\n";
    return o.str();
}

#endif
