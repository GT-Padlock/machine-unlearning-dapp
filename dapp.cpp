#include <bits/stdc++.h>
#include <vector>
// #include </usr/include/c++/11/vector>
#include <vector>
#include "DynFrs.h"
#include "roc_auc.h"
#include <stdio.h>
#include <iostream>
#include "3rdparty/cpp-httplib/httplib.h"
#include "3rdparty/picojson/picojson.h"
#include <unordered_set>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <openssl/sha.h>
using namespace std;
using namespace std::chrono;
vector<vector<Tx>> X_train, X_test;
vector<Ty> Y_train, Y_test;
string dataset;
std::string trim(const std::string &s)
{
    size_t start = s.find_first_not_of(" \t\n\r");
    size_t end = s.find_last_not_of(" \t\n\r");
    return (start == std::string::npos) ? "" : s.substr(start, end - start + 1);
}
auto t_start = high_resolution_clock::now(), t_end = t_start;
picojson::value input_obj;
unordered_map<string, int> T_default = {
    {"Purchase", 250},
    {"Vaccine", 250},
    {"Adult", 100},
    {"Bank", 250},
    {"Heart", 150},
    {"Diabetes", 250},
    {"NoShow", 250},
    {"Synthetic", 150},
    {"Higgs", 100},
};

unordered_map<string, int> k_default = {
    {"Purchase", 10},
    {"Vaccine", 10},
    {"Adult", 10},
    {"Bank", 10},
    {"Heart", 10},
    {"Diabetes", 10},
    {"NoShow", 10},
    {"Synthetic", 10},
    {"Higgs", 10},
};

unordered_map<string, int> d_default = {
    {"Purchase", 10},
    {"Vaccine", 20},
    {"Adult", 20},
    {"Bank", 20},
    {"Heart", 15},
    {"Diabetes", 30},
    {"NoShow", 20},
    {"Synthetic", 40},
    {"Higgs", 30},
};

unordered_map<string, int> s_default = {
    {"Purchase", 30},
    {"Vaccine", 5},
    {"Adult", 30},
    {"Bank", 40},
    {"Heart", 5},
    {"Diabetes", 5},
    {"NoShow", 5},
    {"Synthetic", 30},
    {"Higgs", 20},
};

const int BASE_PATH_SZ = 64;
const int PATH_SZ = 128;
char basePath[BASE_PATH_SZ] = "";

template <typename Tx, typename Ty>
void remove_user_samples(std::vector<std::vector<Tx>> &X,
                         std::vector<Ty> &Y,
                         const std::vector<std::string> &user_ids,
                         const std::string &user_id)
{
    std::vector<std::vector<Tx>> new_X;
    std::vector<Ty> new_Y;

    for (size_t i = 0; i < Y.size(); ++i)
    {
        if (user_ids[i] != user_id)
        {
            new_X.push_back(X[i]);
            new_Y.push_back(Y[i]);
        }
    }

    X = std::move(new_X);
    Y = std::move(new_Y);
}

std::string clean_utf8(const std::string &raw)
{
    std::string cleaned;
    for (char c : raw)
    {
        if (c >= 32 || c == '\n' || c == '\t')
        {
            cleaned += c;
        }
    }
    return cleaned;
}

std::unordered_map<std::string, std::vector<int>> user_to_indices;
std::vector<std::string> user_ids;
// Verificar tamanhos plausíveis
void load_file(const string &filename, vector<vector<Tx>> &X, vector<Ty> &Y)
{
    ifstream in(filename);
    in.imbue(std::locale::classic());
    if (!in)
    {
        cerr << "[ERRO] Falha ao abrir arquivo: " << filename << endl;
        exit(1);
    }

    int n, m;
    in >> n >> m; // m inclui atributos + 1 (classe) + 1 (user_id)

    if (n <= 0 || m <= 2 || m >= 10000 || n >= 10000000)
    {
        cerr << "[ERRO] Valores inválidos no arquivo: n=" << n << ", m=" << m << endl;
        exit(1);
    }

    X.assign(n, std::vector<Tx>(m - 1)); // -2: última coluna é classe, penúltima é user_id
    Y.assign(n, Ty{});

    std::string user_id;
    for (int i = 0; i < n; ++i)
    {
        for (int j = 0; j < m - 1; ++j)
        {
            in >> X[i][j];
        }
        in >> Y[i];
        in >> user_id;
        user_ids.push_back(user_id);
        user_to_indices[user_id].push_back(i);
    }
}

std::string sanitize_json(const std::string &s)
{
    std::string out;
    for (char c : s)
    {
        if (c >= 0x20 || c == '\n' || c == '\t')
            out += c;
        else
            out += ' '; // substitui por espaço
    }
    return out;
}
void delete_indices_from_vector(std::vector<std::string> &v, const std::vector<int> &indices)
{
    if (indices.empty())
        return;

    std::unordered_set<int> to_delete(indices.begin(), indices.end());
    std::vector<std::string> new_v;
    new_v.reserve(v.size() - to_delete.size());

    for (int i = 0; i < (int)v.size(); ++i)
    {
        if (to_delete.count(i) == 0)
        {
            new_v.push_back(std::move(v[i]));
        }
    }

    v = std::move(new_v);
}

std::unordered_set<std::string> load_removed_users()
{
    std::unordered_set<std::string> removed_users;

    std::ifstream file("/tmp/removed_users.txt");
    std::string line;
    while (std::getline(file, line))
    {
        // Remove espaços à esquerda/direita
        line.erase(0, line.find_first_not_of(" \t\r\n"));
        line.erase(line.find_last_not_of(" \t\r\n") + 1);

        // Remove aspas, se houver
        if (!line.empty() && line.front() == '"' && line.back() == '"')
        {
            line = line.substr(1, line.size() - 2);
        }
        else if (!line.empty() && line.front() == '\'' && line.back() == '\'')
        {
            line = line.substr(1, line.size() - 2);
        }

        if (!line.empty())
        {
            removed_users.insert(line);
        }
    }
    return removed_users;
}

std::unordered_set<std::string> removed_users = load_removed_users();
void save_removed_user(const std::string &user_id)
{
    extern std::unordered_set<std::string> removed_users;
    removed_users = load_removed_users();

    // Adiciona à memória
    removed_users.insert(user_id);

    // Append no arquivo
    std::ofstream file("/tmp/removed_users.txt", std::ios::app);
    if (!file)
    {
        std::cerr << "[ERRO] Falha ao abrir removed_users.txt para escrita\n";
        return;
    }
    file << user_id << '\n';
    file.close();
}

double eval(random_forest &RF, const vector<vector<Tx>> &X_test, const vector<Ty> &Y_test, bool auc = 0)
{

    vector<double> res, pred(X_test.size());
    int correct = 0;
    for (int i = 0; i < X_test.size(); ++i)
    {
        const auto &X = X_test[i];
        const auto &Y = Y_test[i];

        RF.qry(X, res);
        pred[i] = res[1];
        correct += (pred[i] >= 0.5) == Y_test[i];
    }
    double result = (double)correct / Y_test.size();
    if (auc)
        result = roc_auc(Y_test, pred);
    return result;
}

int unlearn_user_fixed(random_forest &RF, const std::string &user_id, std::unordered_set<std::string> &removed_users)
{
    if (removed_users.count(user_id))
    {
        std::cerr << "[INFO] Usuário '" << user_id << "' já foi removido anteriormente.\n";
        return 0;
    }
    if (!user_to_indices.contains(user_id) || user_to_indices[user_id].empty())
    {
        std::cerr << "[ERRO] Usuário não encontrado ou sem amostras: " << user_id << std::endl;
        return 0;
    }
    const auto &indices = user_to_indices[user_id];
    if (indices.empty())
    {
        cerr << "[AVISO] Nenhuma amostra para usuário: " << user_id << endl;
        return 0;
    }
    t_start = high_resolution_clock::now();

    RF.del(indices);

    // Reconstruir índice
    user_to_indices.erase(user_id);
    removed_users.insert(user_id);
    save_removed_user(user_id);

    for (int i = 0; i < (int)user_ids.size(); ++i)
    {
        user_to_indices[user_ids[i]].push_back(i);
    }
    t_end = high_resolution_clock::now();
    long long elapsed = std::chrono::duration_cast<std::chrono::microseconds>(t_end - t_start).count();
    std::cerr << "[LOG] Removidas " << indices.size() << " amostras do usuário '" << user_id
              << "' em " << elapsed << "us" << std::endl;

    return static_cast<int>(indices.size());
}

int unlearn_time_fixed(random_forest &RF, long long time_us)
{
    vector<int> id(X_train.size());
    for (int i = 0; i < id.size(); ++i)
        id[i] = i;
    shuffle(id.begin(), id.end(), mt);

    int cnt = 0;
    long long elapsed = 0;
    for (; elapsed < time_us && cnt < X_train.size(); ++cnt)
    {
        t_start = high_resolution_clock::now();
        RF.del(id[cnt]);
        t_end = high_resolution_clock::now();
        elapsed += duration_cast<microseconds>(t_end - t_start).count();
    }

    return cnt;
}

int unlearn_count_fixed(random_forest &RF, int count)
{
    int max_count = static_cast<int>(X_train.size());
    cerr << "[LOG] Quantidade de amostras a desaprender: " << count << endl;
    cerr << "[LOG} Quantidade total de amostras: " << max_count << endl;
    if (count > max_count)
    {
        cerr << "[AVISO] Reduzindo -unl_cnt de " << count << " para " << max_count << " (tamanho do treino)\n";
        count = max_count;
    }

    vector<int> id(max_count);
    for (int i = 0; i < max_count; ++i)
        id[i] = i;
    shuffle(id.begin(), id.end(), mt);

    int cnt = 0;
    long long elapsed = 0;

    if (!dly)
    {
        for (; cnt < count; ++cnt)
        {
            t_start = high_resolution_clock::now();
            RF.del(id[cnt]);
            t_end = high_resolution_clock::now();
            elapsed += duration_cast<microseconds>(t_end - t_start).count();
        }
    }
    else
    {
        vector<int> to_del;
        to_del.reserve(count); // ← protegido agora

        for (; cnt < count; ++cnt)
        {
            to_del.push_back(id[cnt]);
        }

        t_start = high_resolution_clock::now();
        RF.del(to_del);
        t_end = high_resolution_clock::now();
        elapsed = duration_cast<microseconds>(t_end - t_start).count();
    }
    cerr << "[LOG] Tempo gasto para desaprender (microsec): " << elapsed << std::endl;
    return elapsed;
}

void upd(long long &sum, long long &min, long long &max, int t)
{
    sum += t;
    if (min == -1 || min > t)
        min = t;
    if (max == -1 || max < t)
        max = t;
}

void online_mixed_data_stream(random_forest &RF, int n_add, int n_del, int n_qry, bool print = false)
{

    if (n_add < 0 || n_del < 0 || n_qry < 0)
    {
        std::cerr << "[ERRO] Parâmetros negativos em -stream." << std::endl;
        return;
    }

    size_t total_ops = static_cast<size_t>(n_add) + static_cast<size_t>(n_del) + static_cast<size_t>(n_qry);

    vector<double> res;
    int size = Y_train.size();

    long long cur;
    long long add_sum = 0, add_min = -1, add_max = -1;
    long long del_sum = 0, del_min = -1, del_max = -1;
    long long qry_sum = 0, qry_min = -1, qry_max = -1;

    unordered_map<int, bool> del;

    vector<pair<int, int>> ops;

    ops.reserve(total_ops); // ← protegido agora contra alocações absurdas

    for (int i = 0; i < n_add; ++i)
        ops.emplace_back(0, i);
    for (int i = 0; i < n_del; ++i)
        ops.emplace_back(1, i);
    for (int i = 0; i < n_qry; ++i)
        ops.emplace_back(2, i);

    shuffle(ops.begin(), ops.end(), mt);

    int n_correct = 0;
    for (size_t i = 0; i < total_ops; ++i)
    {
        int op = ops[i].first;
        int id = ops[i].second;

        const auto &X = X_test[i % X_test.size()];
        const auto &Y = Y_test[i % Y_test.size()];

        if (op == 0)
        {
            t_start = high_resolution_clock::now();
            t_end = high_resolution_clock::now();

            cur = duration_cast<microseconds>(t_end - t_start).count();
            upd(add_sum, add_min, add_max, cur);
            size += 1;
            if (print)
                cerr << i << " add: " << cur << endl;
        }
        else if (op == 1)
        {
            int id = randint(0, size - 1);
            while (del.count(id))
                id = randint(0, size - 1);

            t_start = high_resolution_clock::now();
            t_end = high_resolution_clock::now();

            cur = duration_cast<microseconds>(t_end - t_start).count();
            upd(del_sum, del_min, del_max, cur);
            del[id] = true;
            if (print)
                cerr << i << " del: " << cur << endl;
        }
        else if (op == 2)
        {
            t_start = high_resolution_clock::now();
            t_end = high_resolution_clock::now();

            cur = duration_cast<microseconds>(t_end - t_start).count();
            upd(qry_sum, qry_min, qry_max, cur);
            n_correct += (res[1] >= 0.5) == Y;
            if (print)
                cerr << i << " qry: " << cur << endl;
        }
    }

    cout << "add request:\tmean " << (float)add_sum / n_add << "\tmin " << add_min << "\tmax " << add_max << endl;
    cout << "del request:\tmean " << (float)del_sum / n_del << "\tmin " << del_min << "\tmax " << del_max << endl;
    cout << "qry request:\tmean " << (float)qry_sum / n_qry << "\tmin " << qry_min << "\tmax " << qry_max << endl;
    cout << (float)n_correct / n_qry << endl;
}

std::string sha256_file(const std::string &filename)
{
    std::ifstream file(filename, std::ios::binary);
    if (!file)
    {
        std::cerr << "[ERRO] Não foi possível abrir o arquivo: " << filename << std::endl;
        return "";
    }

    SHA256_CTX ctx;
    SHA256_Init(&ctx);

    // lê em blocos para eficiência
    char buffer[8192];
    while (file.good())
    {
        file.read(buffer, sizeof(buffer));
        SHA256_Update(&ctx, buffer, file.gcount());
    }

    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256_Final(hash, &ctx);

    // converte hash para string hexadecimal
    std::ostringstream result;
    for (unsigned char c : hash)
        result << std::hex << std::setw(2) << std::setfill('0') << (int)c;

    return result.str();
}

std::string gerar_hash_modelo()
{
    const std::string filename = "./rf_model.bin";
    std::ifstream file(filename, std::ios::binary);

    if (!file)
    {
        std::cerr << "[ERRO] Não foi possível abrir " << filename << " para gerar hash." << std::endl;
        return "";
    }

    SHA256_CTX ctx;
    SHA256_Init(&ctx);

    char buffer[8192];
    while (file.read(buffer, sizeof(buffer)))
    {
        SHA256_Update(&ctx, buffer, file.gcount());
    }
    // Último bloco (caso não preencha o buffer)
    if (file.gcount() > 0)
    {
        SHA256_Update(&ctx, buffer, file.gcount());
    }

    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256_Final(hash, &ctx);

    std::ostringstream result;
    for (int i = 0; i < SHA256_DIGEST_LENGTH; ++i)
    {
        result << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
    }

    std::string hash_str = result.str();
    std::cerr << "[HASH] Modelo (" << filename << "): " << hash_str << std::endl;
    return hash_str;
}

int predict(random_forest &RF, const std::vector<double> &features)
{
    std::vector<double> votes(RF.C, 0.0);

    // percorre todas as árvores
    for (int t = 0; t < RF.T; ++t)
    {
        double p = RF.tr[t]->qry(features); // probabilidade da classe 1
        votes[0] += 1 - p;                  // classe 0
        votes[1] += p;                      // classe 1
    }

    // normaliza votos
    for (int c = 0; c < RF.C; ++c)
        votes[c] /= RF.T;

    // pega a classe com maior voto
    int best_class = 0;
    double max_vote = votes[0];
    for (int c = 1; c < RF.C; ++c)
    {
        if (votes[c] > max_vote)
        {
            max_vote = votes[c];
            best_class = c;
        }
    }

    return best_class;
}
void predict_availability(const picojson::object &query, random_forest &RF, picojson::object &response)
{
    if (!query.count("routes") || !query.at("routes").is<picojson::array>())
    {
        response["error"] = picojson::value("Campo 'routes' ausente ou inválido");
        return;
    }

    const auto &routes = query.at("routes").get<picojson::array>();
    picojson::array results_array;

    for (const auto &route_val : routes)
    {
        if (!route_val.is<picojson::array>())
            continue;
        const auto &route = route_val.get<picojson::array>();

        if (route.size() < 3)
            continue; // precisa de pelo menos timestamp, lat, long

        double timestamp = route[0].get<double>();
        double lat = route[1].get<double>();
        double lon = route[2].get<double>();

        std::vector<double> features = {
            timestamp, // timestamp
            0.0,       // totem_id (não fornecido)
            lat,       // lat
            lon,       // long
            0.0,       // disponibilidade
            0.0        // demanda
        };

        int prediction = predict(RF, features);

        picojson::object res;
        res["timestamp"] = picojson::value(timestamp);
        res["lat"] = picojson::value(lat);
        res["long"] = picojson::value(lon);
        res["prediction"] = picojson::value((double)prediction);
        res["status"] = picojson::value(prediction == 1
                                            ? "Baixa disponibilidade prevista"
                                            : "Bicicletas disponíveis");

        results_array.push_back(picojson::value(res));
    }

    response["result"] = picojson::value(results_array);
}

std::string to_hex(const std::string &input)
{
    static const char *hex_digits = "0123456789abcdef";
    std::string output;
    output.reserve(input.size() * 2);
    for (unsigned char c : input)
    {
        output.push_back(hex_digits[c >> 4]);
        output.push_back(hex_digits[c & 0x0f]);
    }
    return output;
}

void generate_cartesi_output(httplib::Client &cli, const std::string output_type, const std::string &payload) {
    picojson::object obj;
    obj["payload"] = picojson::value("0x" + to_hex(payload));

    std::string json_body = picojson::value(obj).serialize(false);
    std::cerr << "[DEBUG] Enviando " << output_type << ": " << json_body << std::endl;
    char path[PATH_SZ];
    std::sprintf(path, "%s/%s", basePath, output_type.c_str());
    std::cerr << "[DEBUG] Endpoint: " << path << std::endl;
    auto res = cli.Post(path, json_body, "application/json");

    if (!res)
    {
        std::cerr << "[ERRO] Falha ao enviar " + output_type + ": " << res.error() << std::endl;
        return;
    }

    if (res->status != 202 && res->status != 200)
    {
        std::cerr << "[ERRO] código HTTP " << res->status << ": " << res->body << std::endl;
    }
    else
    {
        std::cerr << "[OK] " + output_type + " enviado com sucesso!" << std::endl;
    }
}

void enviar_hash_blockchain(httplib::Client &cli, const std::string &hash)
{
    picojson::object obj;
    obj["payload"] = picojson::value(to_hex(hash));

    std::string json_body = picojson::value(obj).serialize(false);
    std::cerr << "[DEBUG] Enviando hash do modelo para blockchain: " << json_body << std::endl;

    auto res = cli.Post("/report", json_body, "application/json");

    if (!res)
    {
        std::cerr << "[ERRO] Falha ao enviar hash à blockchain: " << res.error() << std::endl;
        return;
    }

    if (res->status != 202 && res->status != 200)
    {
        std::cerr << "[ERRO] Blockchain retornou código HTTP " << res->status << ": " << res->body << std::endl;
    }
    else
    {
        std::cerr << "[OK] Hash do modelo enviado com sucesso!" << std::endl;
    }
}
int T = 100, k = 10, max_dep = 20, n_unlearn = 0, mode = 1;
long long time_us = 0;
string data_dir = "./";
vector<string> tasks;

void parse(int argc, char *args[], const picojson::value &input_json = picojson::value())
{
    // Reset global vars para reentrância segura
    tasks.clear();
    dataset.clear();
    T = 100;
    k = 10;
    max_dep = 20;
    p_tries = 30;
    dly = 1;
    mode = 1;

    input_obj = input_json;
    vector<string> flags;

    for (int i = 1; i < argc; ++i)
        flags.emplace_back(args[i]);

    if (input_obj.is<picojson::object>())
    {
        const auto &obj = input_obj.get<picojson::object>();

        if (obj.count("data") && obj.at("data").is<string>())
        {
            dataset = obj.at("data").get<string>();
            data_dir = "Datasets/" + dataset + "/";
        }

        if (obj.count("auto") && obj.at("auto").is<bool>() && obj.at("auto").get<bool>())
        {
            T = T_default[dataset];
            k = k_default[dataset];
            max_dep = d_default[dataset];
            p_tries = s_default[dataset];
        }

        if (obj.count("T") && obj.at("T").is<double>())
            T = int(obj.at("T").get<double>());
        if (obj.count("k") && obj.at("k").is<double>())
            k = int(obj.at("k").get<double>());
        if (obj.count("max_dep") && obj.at("max_dep").is<double>())
            max_dep = int(obj.at("max_dep").get<double>());
        if (obj.count("s") && obj.at("s").is<double>())
            p_tries = int(obj.at("s").get<double>());
        if (obj.count("delay") && obj.at("delay").is<double>())
            dly = int(obj.at("delay").get<double>());
        if (obj.count("mode") && obj.at("mode").is<double>())
            mode = int(obj.at("mode").get<double>());

        // Parse de tasks com verificação
        if (obj.count("tasks") && obj.at("tasks").is<picojson::array>())
        {
            const auto &task_arr = obj.at("tasks").get<picojson::array>();
            size_t i = 0;

            while (i < task_arr.size())
            {

                string tp = task_arr[i++].get<string>();

                if (tp == "-acc" || tp == "-auc")
                {
                    tasks.push_back(tp);
                }
                else if ((tp == "-unl_cnt" || tp == "-unl_time") && i < task_arr.size() && task_arr[i].is<double>())
                {
                    tasks.push_back(tp);
                    tasks.push_back(to_string(int(task_arr[i++].get<double>())));
                }
                else if (tp == "-unl_user" && i < task_arr.size() && task_arr[i].is<string>())
                {
                    tasks.push_back(tp);
                    tasks.push_back(task_arr[i++].get<string>());
                }
                else if (tp == "-predict")
                {
                    tasks.push_back(tp);
                    // No CLI não tem "routes", só faz sentido via JSON
                }
                else if (tp == "-stream" && i + 2 < task_arr.size() &&
                         task_arr[i].is<double>() && task_arr[i + 1].is<double>() && task_arr[i + 2].is<double>())
                {
                    tasks.push_back(tp);
                    tasks.push_back(to_string(int(task_arr[i++].get<double>())));
                    tasks.push_back(to_string(int(task_arr[i++].get<double>())));
                    tasks.push_back(to_string(int(task_arr[i++].get<double>())));
                }
                else
                {
                    cerr << "[AVISO] Ignorando tarefa inválida ou malformada: " << tp << endl;
                }
            }
        }
    }
    else
    {
        // Fallback para linha de comando
        for (size_t i = 0; i < flags.size();)
        {
            string tp = flags[i++];

            if (tp == "-data")
                dataset = flags[i++];
            else if (tp == "-auto")
            {
                T = T_default[dataset];
                k = k_default[dataset];
                max_dep = d_default[dataset];
                p_tries = s_default[dataset];
            }
            else if (tp == "-T")
                T = stoi(flags[i++]);
            else if (tp == "-k")
                k = stoi(flags[i++]);
            else if (tp == "-d" || tp == "-max_dep")
                max_dep = stoi(flags[i++]);
            else if (tp == "-s")
                p_tries = stoi(flags[i++]);
            else if (tp == "-dly" || tp == "-delay")
                dly = stoi(flags[i++]);
            else if (tp == "-mode")
                mode = stoi(flags[i++]);
            else if (tp == "-acc" || tp == "-auc")
                tasks.push_back(tp);
            else if (tp == "-unl_cnt" || tp == "-unl_time")
            {
                tasks.push_back(tp);
                tasks.push_back(flags[i++]);
            }
            else if (tp == "-stream")
            {
                tasks.push_back(tp);
                tasks.push_back(flags[i++]);
                tasks.push_back(flags[i++]);
                tasks.push_back(flags[i++]);
            }
            else
                cerr << "[AVISO] Argumento desconhecido: " << tp << endl;
        }

        data_dir = "Datasets/" + dataset + "/";
    }
}
void log_invalid_chars(const std::string &label, const std::string &s)
{
    for (size_t i = 0; i < s.size(); ++i)
    {
        if (static_cast<unsigned char>(s[i]) < 32 && s[i] != '\n' && s[i] != '\t')
        {
            std::cerr << "[WARN " << label << "] Caractere de controle (" << (int)s[i]
                      << ") na posição " << i << std::endl;
        }
    }
}

std::string handle_advance(httplib::Client &cli, random_forest &RF, const picojson::value &input_obj)
{
    picojson::object results;

    if (!input_obj.contains("payload") || !input_obj.get("payload").is<std::string>())
    {
        std::cerr << "[ERRO] Campo 'payload' ausente ou inválido." << std::endl;
        return "reject";
    }

    std::string hex_payload = input_obj.get("payload").get<std::string>();
    std::string json_str;

    // Conversão de hexadecimal para string
    try
    {
        for (size_t i = 0; i + 1 < hex_payload.size(); i += 2)
        {
            std::string byte_str = hex_payload.substr(i, 2);
            unsigned int byte;
            std::stringstream ss;
            ss << std::hex << byte_str;
            ss >> byte;
            json_str += static_cast<char>(byte);
        }
    }
    catch (const std::exception &e)
    {
        std::cerr << "[ERRO] Conversão de hex falhou: " << e.what() << std::endl;
        return "reject";
    }

    // Remover caracteres de controle invisíveis
    json_str.erase(
        std::remove_if(json_str.begin(), json_str.end(), [](char c)
                       { return static_cast<unsigned char>(c) < 32 && c != '\n' && c != '\t'; }),
        json_str.end());

    std::cerr << "[DEBUG HEX] Decodificado: " << json_str << std::endl;

    if (json_str.find('{') == std::string::npos || json_str.find('}') == std::string::npos)
    {
        std::cerr << "[ERRO] JSON decodificado não contém chaves." << std::endl;
        return "reject";
    }

    // Parse JSON
    picojson::value parsed_json;
    std::istringstream json_stream(json_str);
    std::string err = picojson::parse(parsed_json, json_stream);

    if (!err.empty())
    {
        std::cerr << "[ERRO JSON] " << err << std::endl;
        std::cerr << "[CONTEÚDO INVALIDO] " << json_str << std::endl;
        return "reject";
    }

    // Parsing de parâmetros
    parse(0, nullptr, parsed_json);

    std::cerr << "[INFO] Carregando dados de treinamento e teste." << std::endl;
    load_file(data_dir + "train.txt", X_train, Y_train);
    load_file(data_dir + "test.txt", X_test, Y_test);

    std::cerr << "[INFO] Treinando modelo..." << std::endl;
    random_forest RF_new(X_train, Y_train, T, k, max_dep);

    RF = RF_new;

    std::cerr << "[LOG] Modelo treinado." << std::endl;
    const auto &obj = parsed_json.get<picojson::object>();

    if (obj.count("train") && obj.at("train").is<bool>() && obj.at("train").get<bool>())
    {
        std::cerr << "Modelo treinado com sucesso." << std::endl;
    }

    if (obj.count("tasks") && obj.at("tasks").is<picojson::array>())
    {
        const auto &task_arr = obj.at("tasks").get<picojson::array>();
        std::cerr << "[LOG] Executando tarefas..." << std::endl;

        for (size_t i = 0; i < task_arr.size();)
        {
            // Primeiro verifica se é string
            if (!task_arr[i].is<std::string>())
            {
                std::cerr << "[AVISO] Tarefa inválida na posição " << i << std::endl;
                ++i;
                continue;
            }

            std::string tp = task_arr[i++].get<std::string>();
            std::cerr << "[TAREFA] " << tp << std::endl;

            cerr << RF_new.k << "\t";
            t_end = high_resolution_clock::now();

            if (tp == "-acc")
            {
                double acc = eval(RF, X_test, Y_test, 0);
                std::cerr << "Accuracy:\t" << acc << std::endl;
                results["accuracy"] = picojson::value(acc);
            }
            else if (tp == "-auc")
            {
                double auc = eval(RF, X_test, Y_test, 1);
                std::cerr << "AUROC:\t\t" << auc << std::endl;
                results["auroc"] = picojson::value(auc);
            }
            else if (tp == "-unl_time" && i < task_arr.size())
            {
                if (!task_arr[i].is<double>())
                {
                    std::cerr << "[AVISO] Argumento inválido para -unl_time (esperado número)." << std::endl;
                    ++i;
                    continue;
                }
                long long time_us = static_cast<long long>(task_arr[i++].get<double>()) * 1000LL;
                int cnt = unlearn_time_fixed(RF, time_us);
                results["unl_time_ms"] = picojson::value(double(time_us / 1000));
                results["unl_time_cnt"] = picojson::value(double(cnt));
            }
            else if (tp == "-unl_cnt" && i < task_arr.size())
            {
                if (!task_arr[i].is<double>())
                {
                    std::cerr << "[AVISO] Argumento inválido para -unl_cnt (esperado número)." << std::endl;
                    ++i;
                    continue;
                }
                int cnt = static_cast<int>(task_arr[i++].get<double>());
                long long time_us = unlearn_count_fixed(RF, cnt);
                RF.develop();
                RF.n = RF.X.size();
                RF.serialize("./rf_model.bin");
                std::string hash = gerar_hash_modelo();
                generate_cartesi_output(cli, "notice", hash);
                results["unl_cnt"] = picojson::value(double(cnt));
                results["unl_cnt_time_ms"] = picojson::value(double(time_us / 1000));
            }
            else if (tp == "-unl_user" && i < task_arr.size())
            {
                if (!task_arr[i].is<std::string>())
                {
                    std::cerr << "[AVISO] Argumento inválido para -unl_user (esperado string)." << std::endl;
                    ++i;
                    continue;
                }
                std::string user = task_arr[i++].get<std::string>();
                random_forest *RF = random_forest::deserialize("./rf_model.bin");
                extern std::unordered_set<std::string> removed_users;
                int removidas = unlearn_user_fixed(*RF, user, removed_users);
                RF->serialize("./rf_model.bin");
                std::string hash = gerar_hash_modelo();
                generate_cartesi_output(cli, "notice", hash);
                results["unl_user"] = picojson::value(user);
                results["unl_user_cnt"] = picojson::value(double(removidas));
            }
            else if (tp == "-stream" && i + 2 < task_arr.size())
            {
                if (!task_arr[i].is<double>() || !task_arr[i + 1].is<double>() || !task_arr[i + 2].is<double>())
                {
                    std::cerr << "[AVISO] Argumentos inválidos para -stream (esperados 3 números)." << std::endl;
                    i = std::min(i + static_cast<size_t>(3), task_arr.size());
                    continue;
                }
                int n_add = static_cast<int>(task_arr[i++].get<double>());
                int n_del = static_cast<int>(task_arr[i++].get<double>());
                int n_qry = static_cast<int>(task_arr[i++].get<double>());
                online_mixed_data_stream(RF, n_add, n_del, n_qry);
                results["stream"] = picojson::value("executed");
            }
            else
            {
                std::cerr << "[AVISO] Tarefa desconhecida ou mal formatada: " << tp << std::endl;
            }
        }
    }

    std::string output = picojson::value(results).serialize(false);
    std::cerr << "[RESULTADOS]\n"
              << output << std::endl;
    log_invalid_chars("RESULT", output);
    return "accept";
}

std::string handle_inspect(httplib::Client &cli, random_forest &RF, const picojson::value &data)
{
    std::cerr << "[INSPECT] Recebido payload de inspeção." << std::endl;

    if (!data.is<picojson::object>())
    {
        std::cerr << "[ERRO] Dados inválidos em handle_inspect (não é objeto JSON)." << std::endl;
        return R"({"status":"reject"})";
    }

    // Decidir entre payload hex e JSON direto
    picojson::value parsed_json; // será o JSON "interno" usado abaixo
    const auto &incoming = data.get<picojson::object>();

    if (incoming.count("payload") && incoming.at("payload").is<std::string>())
    {
        std::string hex_payload = incoming.at("payload").get<std::string>();
        std::string json_str;
        try
        {
            for (size_t i = 0; i + 1 < hex_payload.size(); i += 2)
            {
                std::string byte_str = hex_payload.substr(i, 2);
                unsigned int byte = 0;
                std::stringstream ss;
                ss << std::hex << byte_str;
                ss >> byte;
                json_str += static_cast<char>(byte);
            }
        }
        catch (const std::exception &e)
        {
            std::cerr << "[ERRO] Conversão de hex falhou: " << e.what() << std::endl;
            return R"({"status":"reject"})";
        }
        json_str.erase(
            std::remove_if(json_str.begin(), json_str.end(), [](char c)
                           { return static_cast<unsigned char>(c) < 0x20 && c != '\n' && c != '\t'; }),
            json_str.end());

        std::cerr << "[DEBUG] JSON decodificado (from hex): " << json_str << std::endl;

        // Parse do JSON decodificado
        std::istringstream iss(json_str);
        std::string err = picojson::parse(parsed_json, iss);
        if (!err.empty())
        {
            std::cerr << "[ERRO JSON inspect] " << err << std::endl;
            return R"({"status":"reject"})";
        }
    }
    else
    {
        // Caso: JSON direto (sem hex) — usamos o objeto recebido diretamente
        parsed_json = data;
    }

    if (!parsed_json.is<picojson::object>())
    {
        std::cerr << "[ERRO] JSON parseado não é um objeto." << std::endl;
        return R"({"status":"reject"})";
    }

    const auto &parsed_obj = parsed_json.get<picojson::object>();
    picojson::object results; // resposta que será serializada

    // Tratar tasks
    if (parsed_obj.count("tasks") && parsed_obj.at("tasks").is<picojson::array>())
    {
        const auto &task_arr = parsed_obj.at("tasks").get<picojson::array>();

        for (const auto &t : task_arr)
        {
            if (!t.is<std::string>())
                continue;
            std::string task = t.get<std::string>();

            if (task == "-predict")
            {
                std::cerr << "[INSPECT] Executando task -predict" << std::endl;

                picojson::array predictions;

                // Rota em lote
                if (parsed_obj.count("routes") && parsed_obj.at("routes").is<picojson::array>())
                {
                    const auto &routes = parsed_obj.at("routes").get<picojson::array>();
                    for (const auto &route_val : routes)
                    {
                        if (!route_val.is<picojson::array>())
                            continue;
                        const auto &route = route_val.get<picojson::array>();
                        if (route.size() < 3)
                        {
                            std::cerr << "[WARN] Route com menos de 3 elementos (ts,lat,long). Ignorando." << std::endl;
                            continue;
                        }

                        double timestamp = route[0].is<double>() ? route[0].get<double>() : 0.0;
                        double lat = route[1].is<double>() ? route[1].get<double>() : 0.0;
                        double lon = route[2].is<double>() ? route[2].get<double>() : 0.0;

                        // Features [timestamp, totem_id=0, lat, long, disponibilidade=0, demanda=0]
                        std::vector<double> features = {timestamp, 0.0, lat, lon, 0.0, 0.0};
                        random_forest *RF = random_forest::deserialize("./rf_model.bin");
                        gerar_hash_modelo();
                        int pred = predict(*RF, features);

                        picojson::object res_obj;
                        res_obj["timestamp"] = picojson::value(timestamp);
                        res_obj["lat"] = picojson::value(lat);
                        res_obj["long"] = picojson::value(lon);
                        res_obj["classe"] = picojson::value((double)pred);
                        res_obj["status"] = picojson::value(pred == 1 ? "Baixa disponibilidade prevista" : "Bicicletas disponíveis");

                        predictions.push_back(picojson::value(res_obj));
                    }
                    results["predictions"] = picojson::value(predictions);
                }
                // Fallback: "query" com campos nomeados
                else if (parsed_obj.count("query") && parsed_obj.at("query").is<picojson::object>())
                {
                    const auto &query = parsed_obj.at("query").get<picojson::object>();
                    predict_availability(query, RF, results);
                }
                else
                {
                    std::cerr << "[ERRO] -predict requerido mas 'routes' ou 'query' ausente." << std::endl;
                    results["error"] = picojson::value("Campo 'routes' ou 'query' ausente para -predict");
                }
            }
        }
    }
    else
    {
        std::cerr << "[ERRO] Nenhuma task encontrada em inspect JSON." << std::endl;
        results["error"] = picojson::value("no tasks");
    }

    // --- Serializa o JSON final ---

    // Serializa o resultado final
    std::string output = picojson::value(results).serialize(false);
    log_invalid_chars("INSPECT_RESULT", output);
    output.erase(
        std::remove_if(output.begin(), output.end(), [](unsigned char c)
                       { return c < 32 && c != '\n' && c != '\t'; }),
        output.end());
    if (!output.empty() && output.back() == '\n')
        output.pop_back();
    // --- Converte para Ethereum hex (raw bytes do JSON) ---
    std::stringstream ss;
    ss << "0x";
    for (unsigned char c : output)
        ss << std::hex << std::setw(2) << std::setfill('0') << (int)c;

    // --- Monta JSON de report corretamente ---
    // Converte uma string para Ethereum hex (0-9a-f)
    std::cerr << "[OUTPUT] " << output << std::endl;
    std::string safe_output = sanitize_json(output);
    std::string hex_payload = "0x" + to_hex(safe_output);
    std::string report_payload = std::string("{\"payload\":\"") + hex_payload + "\"}";
    auto r = cli.Post("/report", report_payload, "application/json");
    std::cerr << "[DEBUG] Enviando para /report: " << report_payload << std::endl;

    // --- Envia para /report e trata 200 ou 202 como sucesso ---
    if (r && (r->status == 200 || r->status == 202))
    {
        std::cout << "[INSPECT] Report enviado com sucesso, status: " << r->status << std::endl;
    }
    else
    {
        std::cerr << "[WARN] Falha ao enviar report via /report, status: "
                  << (r ? r->status : -1) << std::endl;
    }
    // Retorna também o JSON final para debug
    return output;
}

std::string latest_user_input;
std::mutex input_mutex;
std::atomic<bool> has_input(false);
// Thread que escuta input do usuário
void input_listener()
{
    std::string line;
    while (true)
    {
        std::getline(std::cin, line);
        if (!line.empty())
        {
            std::lock_guard<std::mutex> lock(input_mutex);
            latest_user_input = line;
            has_input.store(true);
        }
    }
}
bool dbg = false;
int main(int argc, char *args[])
{
    srand(time(NULL));
    ios::sync_with_stdio(0);

    char *rollup_env = getenv("ROLLUP_HTTP_SERVER_URL");
    bool has_input_json = false;

    // ========== MODO LOCAL (JSON via arquivo ou stdin) ==========
    if (rollup_env == nullptr)
    {
        if (!isatty(fileno(stdin)))
        {
            std::string raw((std::istreambuf_iterator<char>(std::cin)), {});
            std::string cleaned = clean_utf8(raw);
            std::istringstream iss(cleaned);
            std::string err = picojson::parse(input_obj, iss);
            if (!err.empty())
            {
                std::cerr << "[ERRO JSON] " << err << std::endl;
                exit(1);
            }
            else
            {
                has_input_json = true;
            }
        }

        if (has_input_json)
        {
            parse(argc, args, input_obj);

            load_file(data_dir + "train.txt", X_train, Y_train);
            load_file(data_dir + "test.txt", X_test, Y_test);

            p_count = int(sqrt(X_train[0].size())) + 1;

            if (dbg)
            {
                cerr << "train size: " << X_train.size() << ' ' << X_train[0].size() << endl;
                cerr << "test size:  " << X_test.size() << ' ' << X_test[0].size() << endl;
            }

            t_start = high_resolution_clock::now();
            random_forest RF(X_train, Y_train, T, k, max_dep);
            t_end = high_resolution_clock::now();

            auto duration = duration_cast<milliseconds>(t_end - t_start);
            cerr << "Build time:\t" << duration.count() << "ms" << endl;

            for (int i = 0; i < tasks.size();)
            {
                const string &tp = tasks[i++];
                if (tp == "-acc")
                {
                    double acc = eval(RF, X_test, Y_test, false);
                    cout << "Accuracy:\t" << acc << endl;
                }
                else if (tp == "-auc")
                {
                    double auc = eval(RF, X_test, Y_test, true);
                    cout << "AUROC:\t\t" << auc << endl;
                }
                else if (tp == "-unl_time" && i < tasks.size())
                {
                    long long time_us = stoll(tasks[i++]) * 1000LL;
                    int cnt = unlearn_time_fixed(RF, time_us);
                    cout << "Unlearn Time: " << time_us / 1000 << "ms, count: " << cnt << endl;
                }
                else if (tp == "-unl_cnt" && i < tasks.size())
                {
                    int cnt = stoi(tasks[i++]);
                    long long time_us = unlearn_count_fixed(RF, cnt);
                    cout << "Unlearn Count: " << cnt << ", Time: " << time_us / 1000 << "ms" << endl;
                }
                else if (tp == "-stream" && i + 2 < tasks.size())
                {
                    int n_add = stoi(tasks[i++]);
                    int n_del = stoi(tasks[i++]);
                    int n_qry = stoi(tasks[i++]);
                    online_mixed_data_stream(RF, n_add, n_del, n_qry);
                }
                else
                {
                    cerr << "[AVISO] Tarefa desconhecida no modo local: " << tp << endl;
                }
            }

            return 0;
        }

        // ========== MODO SERVIDOR (com ROLLUP_HTTP_SERVER_URL) ==========
    }
    else
    {
        map<string, string (*)(httplib::Client &, random_forest &, const picojson::value &)> handlers = {
            {"advance_state", handle_advance},
            {"inspect_state", handle_inspect},
        };

        // extract host and path from ROLLUP_HTTP_SERVER_URL
        // start at 8 to skip "http://"
        for (int i = 8; i < std::strlen(rollup_env); i++) {
            if (rollup_env[i] == '/') {
                rollup_env[i] = '\0'; // terminate host string
                std::sprintf(basePath, "/%s", rollup_env + i + 1);
                break;
            }
        }
        
        cerr << "HOST " << rollup_env << endl;
        cerr << "BASE PATH " << (basePath[0] ? basePath : "/") << endl;

        httplib::Client cli(rollup_env);
        cli.set_read_timeout(20, 0);
        string status("accept");

        thread input_thread(input_listener);
        input_thread.detach();

        random_forest RF; // reutilizável
        char path[PATH_SZ];
        while (true)
        {
            cerr << "Sending finish" << endl;
            string finish = "{\"status\":\"" + status + "\"}";
            cerr << finish << endl;
            sprintf(path, "%s/finish", basePath);
            auto res = cli.Post(path, finish, "application/json");

            if (!res)
            {
                cerr << "Erro HTTP: " << res.error() << endl;
                break;
            }

            cout << "Received finish status " << res->status << endl;

            if (res->status == 202)
            {
                cout << "No pending rollup request, trying again" << endl;
                // Espera curta antes de tentar novamente (evita loop agressivo)
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            }

            picojson::value rollup_request;
            string err = picojson::parse(rollup_request, res->body);
            if (!err.empty())
            {
                cerr << "Erro ao parsear JSON: " << err << endl;
                status = "reject";
                continue;
            }

            string request_type = rollup_request.get("request_type").get<string>();
            auto it = handlers.find(request_type);
            if (it == handlers.end())
            {
                cerr << "Handler não encontrado para tipo: " << request_type << endl;
                status = "reject";
                continue;
            }

            auto handler = it->second;
            auto data = rollup_request.get("data");

            {
                lock_guard<mutex> lock(input_mutex);
                if (has_input)
                {
                    auto data_obj = data.get<picojson::object>();
                    data_obj["user_input"] = picojson::value(latest_user_input);
                    data = picojson::value(data_obj);
                    has_input = false;
                }
            }

            status = (*handler)(cli, RF, data);
        }
    }
    return 0;
}
