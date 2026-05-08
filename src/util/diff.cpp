#include "diff.h"
#include <sstream>
#include <unordered_map>
#include <cmath>
#include <algorithm>

namespace mygit {
namespace util {

std::vector<std::string> split_lines(const std::string& str) {
    std::vector<std::string> lines;
    std::istringstream stream(str);
    std::string line;
    while (std::getline(stream, line)) {
        lines.push_back(line);
    }
    return lines;
}


std::vector<Edit> compute_diff(const std::vector<std::string>& a, const std::vector<std::string>& b) {
    int n = a.size();
    int m = b.size();
    int max_d = n + m;
    
    if (max_d == 0) return {};

    std::vector<int> v(2 * max_d + 1, 0);
    
    std::vector<std::vector<int>> trace;

    for (int d = 0; d <= max_d; ++d) {
        trace.push_back(v); 
        for (int k = -d; k <= d; k += 2) {
            int x;
            bool down = (k == -d || (k != d && v[max_d + k - 1] < v[max_d + k + 1]));
            
            if (down) {
                x = v[max_d + k + 1];
            } else {
                x = v[max_d + k - 1] + 1;
            }

            int y = x - k;

            while (x < n && y < m && a[x] == b[y]) {
                x++;
                y++;
            }

            v[max_d + k] = x;

            if (x >= n && y >= m) {
                
                std::vector<Edit> script;
                int curr_x = n;
                int curr_y = m;

                for (int td = d; td >= 0; --td) {
                    int tk = curr_x - curr_y;
                    int tx = trace[td][max_d + tk];
                    
                    while (curr_x > tx && curr_y > tx - tk) {
                        script.push_back({' ', a[curr_x - 1]});
                        curr_x--;
                        curr_y--;
                    }

                    if (td == 0) break;

                    bool t_down = (tk == -td || (tk != td && trace[td-1][max_d + tk - 1] < trace[td-1][max_d + tk + 1]));
                    if (t_down) {
                        script.push_back({'+', b[curr_y - 1]});
                        curr_y--;
                    } else {
                        script.push_back({'-', a[curr_x - 1]});
                        curr_x--;
                    }
                }
                
                std::reverse(script.begin(), script.end());
                return script;
            }
        }
    }
    return {};
}

} 
} 
