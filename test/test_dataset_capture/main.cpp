#include "sdk.h"
#include "video_config.h"

#include <atomic>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#ifndef UNIV_CALLBACK
#define UNIV_CALLBACK
#endif

namespace
{

struct Options
{
    std::string scene = "scene";
    std::string out_dir = "../../../dataset_raw";
    std::string config_root = "../../../config";
    int seconds = 0;
};

struct CaptureState
{
    FILE *video_fp = nullptr;
    FILE *csv_fp = nullptr;
    std::atomic<unsigned long long> packet_count{0};
    std::atomic<unsigned long long> byte_count{0};
    std::atomic<unsigned long long> i_count{0};
    std::atomic<unsigned long long> p_count{0};
    std::atomic<int> started_from_i{0};
    timespec start_ts{};
};

std::atomic<int> g_running{1};
CaptureState g_state;

void print_usage(const char *prog)
{
    std::printf(
        "Usage: %s --scene NAME [--seconds N] [--out DIR] [--config-root DIR]\n"
        "\n"
        "Examples:\n"
        "  %s --scene front_normal --seconds 60 --out ../../../dataset_raw\n"
        "  %s --scene dark --out /media/firefly/dataset_raw\n"
        "\n"
        "Notes:\n"
        "  The output .h264 file is the raw camera stream before detection, drawing, or timestamp overlay.\n"
        "  If --seconds is omitted or set to 0, press Ctrl+C to stop.\n",
        prog, prog, prog);
}

std::string sanitize_scene(std::string scene)
{
    if (scene.empty())
    {
        return "scene";
    }

    for (char &ch : scene)
    {
        const bool ok =
            (ch >= 'a' && ch <= 'z') ||
            (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') ||
            ch == '_' || ch == '-';
        if (!ok)
        {
            ch = '_';
        }
    }
    return scene;
}

bool parse_int(const char *text, int *out)
{
    if (!text || !out)
    {
        return false;
    }
    char *end = nullptr;
    long value = std::strtol(text, &end, 10);
    if (*text == '\0' || (end && *end != '\0'))
    {
        return false;
    }
    *out = static_cast<int>(value);
    return true;
}

bool parse_args(int argc, char **argv, Options *opt)
{
    if (!opt)
    {
        return false;
    }

    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0)
        {
            print_usage(argv[0]);
            std::exit(0);
        }
        else if (std::strcmp(argv[i], "--scene") == 0 && i + 1 < argc)
        {
            opt->scene = sanitize_scene(argv[++i]);
        }
        else if (std::strcmp(argv[i], "--seconds") == 0 && i + 1 < argc)
        {
            if (!parse_int(argv[++i], &opt->seconds) || opt->seconds < 0)
            {
                std::fprintf(stderr, "Invalid --seconds value\n");
                return false;
            }
        }
        else if (std::strcmp(argv[i], "--out") == 0 && i + 1 < argc)
        {
            opt->out_dir = argv[++i];
        }
        else if (std::strcmp(argv[i], "--config-root") == 0 && i + 1 < argc)
        {
            opt->config_root = argv[++i];
        }
        else
        {
            std::fprintf(stderr, "Unknown or incomplete argument: %s\n", argv[i]);
            return false;
        }
    }

    return true;
}

bool path_exists(const std::string &path)
{
    struct stat st;
    return stat(path.c_str(), &st) == 0;
}

bool mkdir_recursive(const std::string &path)
{
    if (path.empty() || path == ".")
    {
        return true;
    }
    if (path_exists(path))
    {
        return true;
    }

    std::string current;
    size_t start = 0;

    if (path[0] == '/')
    {
        current = "/";
        start = 1;
    }

    while (start < path.size())
    {
        size_t slash = path.find('/', start);
        std::string part = path.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
        start = (slash == std::string::npos) ? path.size() : slash + 1;

        if (part.empty() || part == ".")
        {
            continue;
        }

        if (!current.empty() && current.back() != '/')
        {
            current += "/";
        }
        current += part;

        if (!path_exists(current) && mkdir(current.c_str(), 0755) != 0)
        {
            std::perror(("mkdir " + current).c_str());
            return false;
        }
    }

    return true;
}

std::string make_timestamp()
{
    std::time_t now = std::time(nullptr);
    std::tm tm_now{};
    localtime_r(&now, &tm_now);

    char buf[32] = {0};
    std::strftime(buf, sizeof(buf), "%Y%m%d_%H%M%S", &tm_now);
    return std::string(buf);
}

long long elapsed_ms()
{
    timespec now{};
    clock_gettime(CLOCK_MONOTONIC, &now);
    long long sec = static_cast<long long>(now.tv_sec - g_state.start_ts.tv_sec);
    long long nsec = static_cast<long long>(now.tv_nsec - g_state.start_ts.tv_nsec);
    return sec * 1000LL + nsec / 1000000LL;
}

void signal_handler(int)
{
    g_running.store(0);
}

void UNIV_CALLBACK on_realplay_data(uint64_t, uint8_t data_type, uint8_t *data, uint32_t data_size)
{
    if (!g_running.load() || !data || data_size == 0 || !g_state.video_fp)
    {
        return;
    }

    if (data_type != 'I' && data_type != 'P')
    {
        return;
    }

    if (!g_state.started_from_i.load())
    {
        if (data_type != 'I')
        {
            return;
        }
        g_state.started_from_i.store(1);
        std::printf("[capture] first I frame received, start writing raw H264\n");
    }

    size_t written = std::fwrite(data, 1, data_size, g_state.video_fp);
    if (written != data_size)
    {
        std::perror("fwrite video");
        g_running.store(0);
        return;
    }

    unsigned long long idx = g_state.packet_count.fetch_add(1) + 1;
    g_state.byte_count.fetch_add(data_size);
    if (data_type == 'I')
    {
        g_state.i_count.fetch_add(1);
    }
    else
    {
        g_state.p_count.fetch_add(1);
    }

    if (g_state.csv_fp)
    {
        std::fprintf(g_state.csv_fp, "%llu,%c,%u,%lld\n",
                     idx,
                     static_cast<char>(data_type),
                     data_size,
                     elapsed_ms());
    }

    if (idx % 250 == 0)
    {
        std::fflush(g_state.video_fp);
        if (g_state.csv_fp)
        {
            std::fflush(g_state.csv_fp);
        }
        std::printf("[capture] packets=%llu size=%.2f MB elapsed=%.1f s\n",
                    idx,
                    static_cast<double>(g_state.byte_count.load()) / 1024.0 / 1024.0,
                    static_cast<double>(elapsed_ms()) / 1000.0);
    }
}

bool apply_video_config(uint64_t user_id, const VideoParamsConfig &cfg)
{
    UNIV_DEV_VIDEO_ENC_PARAM video_cfg;
    std::memset(&video_cfg, 0, sizeof(video_cfg));

    video_cfg.stream = cfg.stream;
    video_cfg.streamType = cfg.streamType;
    video_cfg.videoEncType = cfg.videoEncType;
    video_cfg.videoEncH264Complexity = cfg.videoEncH264Complexity;
    video_cfg.enableSvc = cfg.enableSvc;
    video_cfg.videoEncH265Complexity = cfg.videoEncH265Complexity;
    video_cfg.resolution.width = cfg.width;
    video_cfg.resolution.height = cfg.height;
    video_cfg.videoFrameRate = cfg.videoFrameRate;
    video_cfg.intervalFrameI = cfg.intervalFrameI;
    video_cfg.videoBitrate = cfg.videoBitrate;
    video_cfg.bitrateType = cfg.bitrateType;
    video_cfg.picQuality = cfg.picQuality;
    video_cfg.streamSmooth = cfg.streamSmooth;

    int ret = UNIV_DEV_SetConfig(user_id, UNIV_CFG_VIDEO_ENCODE, &video_cfg, sizeof(video_cfg));
    if (ret != 0)
    {
        std::fprintf(stderr, "[capture] warning: UNIV_DEV_SetConfig returned %d, continue with current camera config\n", ret);
        return false;
    }

    std::printf("[capture] video config: %dx%d fps=%d bitrate=%d enc=%d\n",
                cfg.width,
                cfg.height,
                cfg.videoFrameRate,
                cfg.videoBitrate,
                cfg.videoEncType);
    return true;
}

} // namespace

int main(int argc, char **argv)
{
    Options opt;
    if (!parse_args(argc, argv, &opt))
    {
        print_usage(argv[0]);
        return 1;
    }

    if (!mkdir_recursive(opt.out_dir))
    {
        return 1;
    }

    const std::string timestamp = make_timestamp();
    const std::string base = opt.out_dir + "/" + opt.scene + "_" + timestamp;
    const std::string h264_path = base + ".h264";
    const std::string csv_path = base + ".csv";

    g_state.video_fp = std::fopen(h264_path.c_str(), "wb");
    if (!g_state.video_fp)
    {
        std::perror(("open " + h264_path).c_str());
        return 1;
    }

    g_state.csv_fp = std::fopen(csv_path.c_str(), "w");
    if (!g_state.csv_fp)
    {
        std::perror(("open " + csv_path).c_str());
        std::fclose(g_state.video_fp);
        return 1;
    }
    std::fprintf(g_state.csv_fp, "packet_index,type,size_bytes,elapsed_ms\n");

    const std::string camera_cfg_path = opt.config_root + "/camera_config.txt";
    const std::string video_cfg_path = opt.config_root + "/video_config.txt";
    CameraParamsConfig camera_cfg = camera_params_config_load(camera_cfg_path.c_str());
    VideoParamsConfig video_cfg = video_params_config_load(video_cfg_path.c_str());

    if (camera_cfg.ip[0] == '\0' || camera_cfg.username[0] == '\0' || camera_cfg.port == 0)
    {
        std::fprintf(stderr, "[capture] invalid camera config: %s\n", camera_cfg_path.c_str());
        std::fclose(g_state.csv_fp);
        std::fclose(g_state.video_fp);
        return 1;
    }

    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    std::printf("[capture] output video: %s\n", h264_path.c_str());
    std::printf("[capture] output log  : %s\n", csv_path.c_str());
    std::printf("[capture] scene=%s seconds=%d\n", opt.scene.c_str(), opt.seconds);
    std::printf("[capture] camera=%s:%u user=%s\n", camera_cfg.ip, camera_cfg.port, camera_cfg.username);

    std::printf("SDK Version [%s]\n", UNIV_SDK_GetVersion());
    int ret = UNIV_SDK_Init();
    std::printf("SDK Init retCode [%d]\n", ret);
    UNIV_SDK_SetLogLevel(2);

    UNIV_DEV_LOGIN_PARAM dev;
    std::memset(&dev, 0, sizeof(dev));
    dev.port = camera_cfg.port;
    std::strncpy(dev.ip, camera_cfg.ip, sizeof(dev.ip) - 1);
    std::strncpy(dev.username, camera_cfg.username, sizeof(dev.username) - 1);
    std::strncpy(dev.password, camera_cfg.password, sizeof(dev.password) - 1);

    uint64_t user_id = 0;
    ret = UNIV_DEV_Login(&dev, &user_id);
    std::printf("Login retCode [%d]\n", ret);
    if (ret != 0)
    {
        std::fprintf(stderr, "[capture] login failed\n");
        UNIV_SDK_Cleanup();
        std::fclose(g_state.csv_fp);
        std::fclose(g_state.video_fp);
        return 1;
    }

    apply_video_config(user_id, video_cfg);

    uint64_t play_handle = 0;
    clock_gettime(CLOCK_MONOTONIC, &g_state.start_ts);

    ret = UNIV_DEV_RealPlay(user_id, 0, MAIN, (UNIV_RealDataCallBack)on_realplay_data, &play_handle);
    std::printf("RealPlay retCode [%d]\n", ret);
    if (ret != 0)
    {
        std::fprintf(stderr, "[capture] realplay failed\n");
        UNIV_DEV_Logout(user_id);
        UNIV_SDK_Cleanup();
        std::fclose(g_state.csv_fp);
        std::fclose(g_state.video_fp);
        return 1;
    }

    std::printf("[capture] recording raw H264. Press Ctrl+C to stop.\n");

    while (g_running.load())
    {
        if (opt.seconds > 0 && elapsed_ms() >= static_cast<long long>(opt.seconds) * 1000LL)
        {
            break;
        }
        usleep(100000);
    }

    g_running.store(0);

    ret = UNIV_DEV_StopRealPlay(play_handle);
    std::printf("StopRealPlay retCode [%d]\n", ret);

    ret = UNIV_DEV_Logout(user_id);
    std::printf("Logout retCode [%d]\n", ret);

    UNIV_SDK_Cleanup();

    std::fflush(g_state.video_fp);
    std::fflush(g_state.csv_fp);
    std::fclose(g_state.csv_fp);
    std::fclose(g_state.video_fp);

    std::printf("[capture] done: packets=%llu I=%llu P=%llu size=%.2f MB elapsed=%.1f s\n",
                g_state.packet_count.load(),
                g_state.i_count.load(),
                g_state.p_count.load(),
                static_cast<double>(g_state.byte_count.load()) / 1024.0 / 1024.0,
                static_cast<double>(elapsed_ms()) / 1000.0);
    std::printf("[capture] saved: %s\n", h264_path.c_str());
    std::printf("[capture] ffmpeg example:\n");
    std::printf("  ffmpeg -f h264 -r %d -i %s -vf fps=1 %s/%s_%%06d.jpg\n",
                video_cfg.videoFrameRate > 0 ? video_cfg.videoFrameRate : 25,
                h264_path.c_str(),
                opt.out_dir.c_str(),
                opt.scene.c_str());

    return 0;
}
