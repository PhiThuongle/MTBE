/******************************************************************************
*
* bench_mtbe.cpp
*
* Benchmark reproducing Table 4 (Le et al. [17] MTBE, RELIC BLS12-381).
*
* Setting "N users, threshold t, G groups":
*   - N users are split evenly into G groups (user u -> group (u-1) % G),
*     KeyGen for all N users.
*   - Encryption policy: all G groups, each with its member list and
*     threshold t.
*   - Encryption            : Encrypt(policy) -> header + G session keys
*   - Partial decryption    : the first t members of group 0 each run
*                             Decrypt; reported = total for t users
*                             (per-user average is also given)
*   - Collaborative decrypt : Recover from the t partial keys
*   - Each run compares the recovered key with the session key of group 0.
*
* Usage:
*   bench_mtbe [runs] [out.csv]                  5 settings of Table 4
*   bench_mtbe <runs> <out.csv> N t G [N t G...] custom settings
*
* Output:
*   out.csv          one row per setting, incl. machine configuration
*   out_report.txt   machine configuration + parameters + result table
*
******************************************************************************/

#include "mtbe.h"
#include "sysinfo.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace std;
using Clock = chrono::steady_clock;

struct Setting { int N; int t; int G; };

struct Stat
{
    vector<double> v;
    void add(double x) { v.push_back(x); }
    double mean() const
    {
        double s = 0; for(double x : v) s += x;
        return v.empty() ? 0 : s / v.size();
    }
    double sd() const
    {
        if(v.size() < 2) return 0;
        double m = mean(), s = 0;
        for(double x : v) s += (x - m) * (x - m);
        return sqrt(s / (v.size() - 1));
    }
};

static double ms(Clock::time_point a, Clock::time_point b)
{
    return chrono::duration<double, milli>(b - a).count();
}

static string ReportName(const string& csv)
{
    size_t dot = csv.find_last_of('.');
    size_t sep = csv.find_last_of("/\\");
    string base = (dot != string::npos && (sep == string::npos || dot > sep))
                  ? csv.substr(0, dot) : csv;
    return base + "_report.txt";
}

int main(int argc, char** argv)
{
    int runs = (argc > 1) ? atoi(argv[1]) : 30;
    string csv = (argc > 2) ? argv[2] : "table4_results.csv";
    if(runs < 1) runs = 1;

    vector<Setting> settings = {
        {50, 5, 4}, {60, 6, 4}, {70, 7, 4}, {80, 8, 4}, {90, 10, 4}
    };
    if(argc > 3)
    {
        if((argc - 3) % 3 != 0)
        {
            cerr << "Usage: bench_mtbe <runs> <out.csv> N t G [N t G ...]\n";
            return 1;
        }
        settings.clear();
        for(int i = 3; i + 2 < argc; i += 3)
            settings.push_back({ atoi(argv[i]), atoi(argv[i + 1]), atoi(argv[i + 2]) });
    }

    for(const auto& s : settings)
    {
        if(s.N < 1 || s.t < 1 || s.G < 1 || s.N > MAX_USERS || s.G > MAX_GROUPS
           || (s.N + s.G - 1) / s.G > MAX_GROUP_SIZE || s.t > s.N / s.G)
        {
            cerr << "Invalid setting N=" << s.N << " t=" << s.t << " G=" << s.G
                 << " (need N<=" << MAX_USERS << ", G<=" << MAX_GROUPS
                 << ", t <= N/G)\n";
            return 1;
        }
    }

    PublicParams pp;
    MasterKey msk;
    if(!Setup(pp, msk, MAX_USERS, MAX_GROUPS, MAX_GROUP_SIZE))
    {
        cerr << "Setup failed\n";
        return 1;
    }

    const string library = string("RELIC ") + RLC_VERSION + ", BLS12-381 (FP_PRIME="
                         + to_string(FP_PRIME) + ")";
    MachineInfo mi = GetMachineInfo();
    string machine = MachineInfoText(mi, library);

    ostringstream table;
    table << left << setw(34) << "Cau hinh"
          << right << setw(10) << "MaHoa(ms)"
          << setw(14) << "GMphan(ms)"
          << setw(12) << "GM/nguoi"
          << setw(11) << "GMhtac(ms)"
          << setw(9) << "DUNG" << "\n";

    cout << "==========================================================\n"
         << " Benchmark Bang 4 - he ma hoa Le et al. MTBE (RELIC, BLS12-381)\n"
         << "==========================================================\n"
         << machine
         << "So lan chay/cau hinh : " << runs << " (+1 lan khoi dong, khong tinh)\n\n"
         << table.str();

    ofstream out(csv);
    if(!out)
    {
        cerr << "Cannot write " << csv << "\n";
        return 1;
    }
    out << "setting,N,t,G,group_size,runs,correct_runs,"
           "enc_ms_mean,enc_ms_sd,"
           "pdec_total_ms_mean,pdec_total_ms_sd,pdec_per_user_ms_mean,"
           "cdec_ms_mean,cdec_ms_sd,"
           "timestamp,computer,cpu,cpu_mhz,cores,threads,ram_gb,os,compiler,library\n";

    for(const auto& s : settings)
    {
        vector<SecretKey> sks(s.N);
        vector<vector<int>> members(s.G);
        for(int u = 1; u <= s.N; ++u)
        {
            int g = (u - 1) % s.G;
            members[g].push_back(u);

            UserIdentity id;
            id.uid = u;
            id.groupID.assign(MAX_GROUPS, "");
            id.groupID[g] = "user" + to_string(u) + "@group" + to_string(g);
            if(!KeyGen(pp, msk, id, sks[u - 1]))
            {
                cerr << "KeyGen failed\n";
                return 1;
            }
        }

        EncryptionPolicy policy;
        for(int g = 0; g < s.G; ++g)
        {
            TargetGroup tg;
            tg.gid = g;
            tg.threshold = s.t;
            tg.users = members[g];
            policy.groups.push_back(tg);
        }

        Stat enc, pdec, cdec;
        int correct = 0;

        for(int r = 0; r <= runs; ++r)
        {
            CipherHeader hdr;
            vector<SessionKey> keys;

            auto t0 = Clock::now();
            bool ok = Encrypt(pp, policy, hdr, keys);
            auto t1 = Clock::now();
            if(!ok) { cerr << "Encrypt failed\n"; return 1; }

            vector<PartialKey> partials(s.t);
            auto t2 = Clock::now();
            for(int i = 0; i < s.t; ++i)
            {
                int uid = members[0][i];
                if(!Decrypt(pp, hdr, sks[uid - 1], 0, partials[i]))
                {
                    cerr << "Decrypt failed\n";
                    return 1;
                }
            }
            auto t3 = Clock::now();

            SessionKey rec;
            auto t4 = Clock::now();
            ok = Recover(pp, partials, s.t, rec);
            auto t5 = Clock::now();
            if(!ok) { cerr << "Recover failed\n"; return 1; }

            bool match = (gt_cmp(rec.value, keys[0].value) == RLC_EQ);

            for(auto& p : partials) { gt_free(p.value); }
            gt_free(rec.value);
            for(auto& k : keys) { gt_free(k.value); }
            g1_free(hdr.C1);
            g2_free(hdr.C2);

            if(r == 0) continue;   // warm-up

            enc.add(ms(t0, t1));
            pdec.add(ms(t2, t3));
            cdec.add(ms(t4, t5));
            if(match) ++correct;
        }

        for(auto& sk : sks) for(auto& e : sk.sk) { g1_free(e); }

        char name[96];
        snprintf(name, sizeof(name), "%d_users_threshold_%d_%d_groups", s.N, s.t, s.G);
        int gsize = (int)members[0].size();

        ostringstream row;
        row << left << setw(34) << name << right << fixed << setprecision(3)
            << setw(10) << enc.mean()
            << setw(14) << pdec.mean()
            << setw(12) << pdec.mean() / s.t
            << setw(11) << cdec.mean()
            << setw(6) << correct << "/" << runs << "\n";
        cout << row.str() << flush;
        table << row.str();

        out << name << "," << s.N << "," << s.t << "," << s.G << "," << gsize << ","
            << runs << "," << correct << "," << fixed << setprecision(4)
            << enc.mean() << "," << enc.sd() << ","
            << pdec.mean() << "," << pdec.sd() << "," << pdec.mean() / s.t << ","
            << cdec.mean() << "," << cdec.sd() << ","
            << mi.timestamp << "," << CsvSafe(mi.computer) << "," << CsvSafe(mi.cpu) << ","
            << mi.cpuMHz << "," << mi.physicalCores << "," << mi.logicalThreads << ","
            << setprecision(1) << mi.ramGB << "," << CsvSafe(mi.os) << ","
            << CsvSafe(mi.compiler) << "," << CsvSafe(library) << "\n";
    }

    string report = ReportName(csv);
    ofstream rep(report);
    rep << "Bang 4 - Hieu nang he ma hoa Le et al. [17] MTBE\n"
        << "====================================================\n\n"
        << "[Cau hinh may]\n" << machine << "\n"
        << "[Giao thuc thuc nghiem]\n"
        << "So lan chay moi cau hinh: " << runs << " (+1 lan khoi dong, khong tinh); gia tri la trung binh (ms)\n"
        << "N nguoi chia deu vao G nhom; moi nhom co nguong t\n"
        << "GMphan = tong thoi gian giai ma tung phan cua t thanh vien mot nhom\n"
        << "GMhoptac = Recover tu t khoa thanh phan\n"
        << "DUNG = so lan khoa khoi phuc == khoa phien luc ma hoa\n"
        << "LUU Y: ban cai dat MTBE trong repo la ban rut gon; DUNG du kien bang 0.\n\n"
        << "[Ket qua]\n" << table.str();

    cout << "\nKet qua da luu tai:\n  " << csv << "\n  " << report << "\n";
    CleanRelic();
    return 0;
}
