#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

// The legacy generator enumerates 6,309 columns for each of 3,643 rows.
// Keep the full ID space, including its extra margin at the image edges.
int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: provinces export-dir output.txt\n";
        return 2;
    }
    constexpr int count = 6309 * 3643;
    std::vector<char> kind(count + 1, 0);
    int totals[3] = {};
    for (int k : {1, 2}) {
        auto path = std::filesystem::path(argv[1]) / (k == 1 ? "landprovinces.txt" : "seaprovinces.txt");
        std::ifstream in(path);
        if (!in)
            throw std::runtime_error("Cannot open " + path.string());
        std::string line;
        while (std::getline(in, line)) {
            int id = 0;
            auto [ptr, err] = std::from_chars(line.data(), line.data() + line.size(), id);
            if (err != std::errc{} || ptr == line.data() + line.size() || *ptr != ';' || id <= 0 ||
                id > count || kind[id] != 0)
                throw std::runtime_error("Duplicate or invalid province ID in " + path.string());
            kind[id] = k;
            ++totals[k];
        }
    }
    if (totals[1] + totals[2] != count)
        throw std::runtime_error("Incomplete coverage");
    std::ofstream out(argv[2]);
    for (int id = 1; id <= count;) {
        if (kind[id] != 1) {
            ++id;
            continue;
        }
        int start = id;
        while (id <= count && kind[id] == 1)
            ++id;
        out << start << ' ' << id - start << '\n';
    }
    out.close();
    std::cout << totals[1] << " land, " << totals[2] << " sea\n";
    return !out;
}
