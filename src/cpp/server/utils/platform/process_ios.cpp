// iPhone: an app may not start other programs, so each engine is a library inside the app. "Starting" one
// loads it and runs its main() on a thread; "stopping" one calls the ogai_stop() hook every engine exports,
// the same path its SIGTERM handler takes. Engines share the app's output, so read_output gives nothing.
#include <lemon/utils/process_platform.h>
#include <lemon/utils/aixlog.hpp>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <arpa/inet.h>
#include <dlfcn.h>
#include <pthread.h>
#include <chrono>
#include <mach-o/dyld.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace lemon::utils {

namespace {

struct Engine {
    void* lib = nullptr;
    std::vector<std::string> args;
    std::vector<char*> argv;
    std::thread thread;
    std::atomic<bool> done{false};
    std::atomic<int> rc{-1};
    std::atomic<uint64_t> thread_id{0};  // pthread_self() of the thread running main()
};

std::mutex g_mutex;
std::map<int, std::shared_ptr<Engine>> g_engines;
int g_next_id = 1000;

std::shared_ptr<Engine> find(ProcessHandle handle) {
    std::lock_guard<std::mutex> lock(g_mutex);
    auto it = g_engines.find(handle.pid);
    return it == g_engines.end() ? nullptr : it->second;
}

std::string basename_of(const std::string& path) {
    auto slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// The engine libraries sit in the app's Frameworks folder, named after the program they replace.
std::string engine_dir() {
    if (const char* dir = std::getenv("OGAI_ENGINE_DIR")) return dir;
    char exe[4096];
    uint32_t size = sizeof(exe);
    if (_NSGetExecutablePath(exe, &size) != 0) return "";
    std::string path(exe);
    auto slash = path.find_last_of('/');
    return (slash == std::string::npos ? std::string(".") : path.substr(0, slash)) + "/Frameworks";
}

void ask_to_stop(const std::shared_ptr<Engine>& engine) {
    if (!engine || engine->done) return;
    // One library copy may run several servers (llama-server for chat, search and voice): stop the one on
    // this engine's thread. It registers as soon as main() sets its handler, so wait briefly for that.
    auto stop_thread = reinterpret_cast<int (*)(uint64_t)>(dlsym(engine->lib, "ogai_stop_thread"));
    if (stop_thread) {
        for (int i = 0; i < 100 && !engine->done; i++) {
            const uint64_t tid = engine->thread_id.load();
            if (tid != 0 && stop_thread(tid)) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        if (!engine->done) LOG(WARNING, "Process") << "Engine never registered its stop handler" << std::endl;
        return;
    }
    auto stop = reinterpret_cast<void (*)()>(dlsym(engine->lib, "ogai_stop"));
    if (stop) {
        stop();
    } else {
        LOG(WARNING, "Process") << "Engine has no ogai_stop(): it keeps running until it ends" << std::endl;
    }
}

}  // namespace

class IOSProcessPlatform : public ProcessPlatform {
public:
    ProcessHandle spawn(const std::string& executable, const std::vector<std::string>& args,
                        const std::string& /*working_dir*/, bool /*inherit_output*/, bool /*filter_health_logs*/,
                        const std::vector<std::pair<std::string, std::string>>& env_vars,
                        const ProcessLineClassifier& /*classify_line*/) override {
        // One app, one environment: an engine's variables apply to the whole app.
        for (const auto& [key, value] : env_vars) setenv(key.c_str(), value.c_str(), 1);

        const std::string name = basename_of(executable);
        const std::string path = engine_dir() + "/" + name;
        // No RTLD_FIRST: the stop hook may live in a library the engine loads (llama-server keeps it in its impl).
        void* lib = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!lib) throw std::runtime_error("Cannot load engine " + path + ": " + dlerror());
        auto entry = reinterpret_cast<int (*)(int, char**)>(dlsym(lib, "main"));
        if (!entry) throw std::runtime_error("Engine " + path + " has no main()");

        auto engine = std::make_shared<Engine>();
        engine->lib = lib;
        engine->args.push_back(name);
        engine->args.insert(engine->args.end(), args.begin(), args.end());
        for (auto& arg : engine->args) engine->argv.push_back(arg.data());
        engine->argv.push_back(nullptr);

        int id;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            id = g_next_id++;
            g_engines[id] = engine;
        }
        engine->thread = std::thread([engine, entry, name] {
            engine->thread_id = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(pthread_self()));
            const int rc = entry(static_cast<int>(engine->args.size()), engine->argv.data());
            engine->rc = rc;
            engine->done = true;
            LOG(INFO, "Process") << name << " ended with " << rc << std::endl;
        });
        LOG(INFO, "Process") << "Started " << name << " in the app (id " << id << ")" << std::endl;
        return ProcessHandle{engine.get(), id};
    }

    void terminate(ProcessHandle handle) override {
        auto engine = find(handle);
        ask_to_stop(engine);
        wait_for_exit(handle, 10);
    }

    bool is_running(ProcessHandle handle) override {
        auto engine = find(handle);
        return engine && !engine->done;
    }

    int get_exit_code(ProcessHandle handle) override {
        auto engine = find(handle);
        return engine && engine->done ? engine->rc.load() : -1;
    }

    int wait_for_exit(ProcessHandle handle, int timeout_seconds) override {
        auto engine = find(handle);
        if (!engine) return -1;
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(timeout_seconds);
        while (!engine->done) {
            if (timeout_seconds >= 0 && std::chrono::steady_clock::now() >= until) return -1;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        return engine->rc;
    }

    int reap(ProcessHandle handle) override {
        auto engine = find(handle);
        if (!engine || !engine->done) return -1;
        if (engine->thread.joinable()) engine->thread.join();
        const int rc = engine->rc;
        std::lock_guard<std::mutex> lock(g_mutex);
        g_engines.erase(handle.pid);
        return rc;
    }

    // A thread can't be killed: the hook is the only way to end an engine.
    void kill(ProcessHandle handle) override { ask_to_stop(find(handle)); }

    void terminate_without_cleanup(ProcessHandle handle) override { ask_to_stop(find(handle)); }

    // Version and device probes run separate programs; on iPhone the engines ship with the app, so there is
    // nothing to probe. Saying so plainly lets callers take their no-answer path.
    int run_with_output(const std::string& executable, const std::vector<std::string>& /*args*/,
                        OutputLineCallback /*on_line*/, const std::string& /*working_dir*/, int /*timeout_seconds*/,
                        bool /*capture_stderr*/,
                        const std::vector<std::pair<std::string, std::string>>& /*env_vars*/) override {
        LOG(DEBUG, "Process") << "No separate programs on iPhone: skipped " << executable << std::endl;
        return -1;
    }

    int find_free_port(int start_port) override {
        for (int port = start_port; port < start_port + 1000; ++port) {
            int sock = socket(AF_INET, SOCK_STREAM, 0);
            if (sock < 0) continue;
            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(port);
            addr.sin_addr.s_addr = inet_addr("127.0.0.1");
            const int result = bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
            close(sock);
            if (result == 0) return port;
        }
        return -1;
    }

    int run_command(const std::string& command, std::string& output, int /*timeout_seconds*/) override {
        output.clear();
        LOG(DEBUG, "Process") << "No shell on iPhone: skipped " << command << std::endl;
        return -1;
    }
};

std::unique_ptr<ProcessPlatform> create_process_platform() {
    return std::make_unique<IOSProcessPlatform>();
}

}  // namespace lemon::utils
