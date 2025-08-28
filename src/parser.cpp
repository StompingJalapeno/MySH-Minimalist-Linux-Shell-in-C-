
// FILE: src/parser.cpp
#include "../include/parser.hpp"
#include "../include/utils.hpp"
#include <sstream>
#include <iostream>

std::vector<Command> parse_pipeline(const std::string &line_in) {
    std::string s = line_in;
    trim(s);
    std::vector<Command> pipeline;
    if (s.empty()) return pipeline;

    // Insert spaces around special tokens, but keep '>>' together.
    std::string spaced;
    for (size_t i = 0; i < s.size();) {
        if (s[i] == '>' && i + 1 < s.size() && s[i+1] == '>') {
            spaced += ' ';
            spaced += '>';
            spaced += '>';
            spaced += ' ';
            i += 2;
        } else if (s[i] == '>' || s[i] == '<' || s[i] == '|' || s[i] == '&') {
            spaced += ' ';
            spaced += s[i];
            spaced += ' ';
            i++;
        } else {
            spaced += s[i];
            i++;
        }
    }

    std::istringstream iss(spaced);
    std::string tok;
    Command cur;
    while (iss >> tok) {
        if (tok == "|") {
            // end current command
            trim(cur.infile); trim(cur.outfile);
            pipeline.push_back(cur);
            cur = Command();
        } else if (tok == "<") {
            if (!(iss >> tok)) break;
            cur.infile = tok;
        } else if (tok == ">") {
            if (!(iss >> tok)) break;
            cur.outfile = tok;
            cur.append = false;
        } else if (tok == ">>") {
            if (!(iss >> tok)) break;
            cur.outfile = tok;
            cur.append = true;
        } else if (tok == "&") {
            // background for the whole pipeline; we mark it on this command (will be propagated later)
            cur.background = true;
        } else {
            cur.args.push_back(tok);
        }
    }
    // push last
    if (!cur.args.empty() || !cur.infile.empty() || !cur.outfile.empty() || cur.background) {
        trim(cur.infile); trim(cur.outfile);
        pipeline.push_back(cur);
    }

    // If any stage has background true, propagate to all stages (background applies to entire pipeline)
    bool bg = false;
    for (auto &c : pipeline) if (c.background) { bg = true; break; }
    if (bg) for (auto &c : pipeline) c.background = true;

    return pipeline;
}
