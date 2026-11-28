#include <bits/stdc++.h>

using namespace std; 

string minWindow(string s, string t) {
        if(t.empty() || t.size() > s.size()) {
            return ""; 
        }

        unordered_map<char, int> in_target;

        for(char ch : t) {
            in_target[ch]++; 
        }

        int target_size = in_target.size();
        int best_start = 0, min_size = INT_MAX;

        int send = 0, start = 0, filled = 0; 
        while(send < s.size()) { 
            char sch = s[send];

            auto it = in_target.find(sch); 
            if(it != in_target.end()) {
                it->second--; 

                if(it->second == 0) {
                    filled++;  
                }

                if(filled == target_size) {
                    while(start < send) {
                        char ch = s[start];
                        auto it_r = in_target.find(ch); 
                        if(it_r != in_target.end()) {
                            if(it_r->second >= 0) {
                                break;
                            }
                            it_r->second++; 
                        }
                        start++;
                    }

                    int cur_dist = send - start + 1;
                    if(cur_dist < min_size) {
                        best_start = start; 
                        min_size = cur_dist; 
                    }
                }
            }
            send++; 
        }

        if(min_size == INT_MAX) {
            return ""; 
        }

        return s.substr(best_start, min_size); 
}