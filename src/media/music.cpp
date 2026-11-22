#include "music.h"
#include <algorithm>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <stdexcept>
#include <thread>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/error.h>
#include <libswresample/swresample.h>
}
namespace earthsiege2 {
namespace {
void check(int status, char const *context) {
  if(status < 0) {
    char text[AV_ERROR_MAX_STRING_SIZE]{};
    av_strerror(status, text, sizeof text);
    throw std::runtime_error{std::string{context} + ": " + text};
  }
}
} // anonymous namespace
struct audio_decoder::state {
  AVFormatContext *file{nullptr};
  AVCodecContext *codec{nullptr};
  AVPacket *packet{av_packet_alloc()};
  AVFrame *frame{av_frame_alloc()};
  SwrContext *resampler{nullptr};
  int stream{-1};
  bool eof{false};
  bool finished{false};
  ~state() {
    swr_free(&resampler);
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&codec);
    avformat_close_input(&file);
  }
};
audio_decoder::audio_decoder(std::filesystem::path const &path) : data{std::make_unique<state>()} {
  auto &s{*data};
  if(!s.packet || !s.frame) {
    throw std::bad_alloc{};
  }
  check(avformat_open_input(&s.file, path.string().c_str(), nullptr, nullptr), "open music");
  check(avformat_find_stream_info(s.file, nullptr), "music stream information");
  s.stream = av_find_best_stream(s.file, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
  check(s.stream, "music audio stream");
  auto parameters = s.file->streams[s.stream]->codecpar;
  auto codec = avcodec_find_decoder(parameters->codec_id);
  if(!codec) {
    throw std::runtime_error{"unsupported music codec"};
  }
  s.codec = avcodec_alloc_context3(codec);
  if(!s.codec) {
    throw std::bad_alloc{};
  }
  check(avcodec_parameters_to_context(s.codec, parameters), "music parameters");
  check(avcodec_open2(s.codec, codec, nullptr), "music decoder");
}
audio_decoder::~audio_decoder() = default;
auto audio_decoder::next()->std::vector<int16_t> {
  auto &s{*data};
  while(!s.finished) {
    int result = avcodec_receive_frame(s.codec, s.frame);
    if(result == AVERROR_EOF) {
      s.finished = true;
      if(!s.resampler) {
        return {};
      }
      std::vector<int16_t> tail(size_t(swr_get_out_samples(s.resampler, 0)) * 2);
      uint8_t *dest = reinterpret_cast<uint8_t *>(tail.data());
      int count = swr_convert(s.resampler, &dest, int(tail.size() / 2), nullptr, 0);
      check(count, "music audio tail");
      tail.resize(size_t(count) * 2);
      return tail;
    }
    if(result != AVERROR(EAGAIN)) {
      check(result, "decode music frame");
      if(!s.resampler) {
        AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
        check(swr_alloc_set_opts2(&s.resampler, &stereo, AV_SAMPLE_FMT_S16, 44100, &s.frame->ch_layout,
                                  static_cast<AVSampleFormat>(s.frame->format), s.frame->sample_rate, 0,
                                  nullptr),
              "music conversion");
        check(swr_init(s.resampler), "music conversion setup");
      }
      std::vector<int16_t> samples(size_t(swr_get_out_samples(s.resampler, s.frame->nb_samples)) * 2);
      uint8_t *dest = reinterpret_cast<uint8_t *>(samples.data());
      int count = swr_convert(s.resampler, &dest, int(samples.size() / 2),
                              const_cast<uint8_t const * *>(s.frame->extended_data), s.frame->nb_samples);
      check(count, "music audio conversion");
      av_frame_unref(s.frame);
      samples.resize(size_t(count) * 2);
      if(!samples.empty()) {
        return samples;
      }
      continue;
    }
    if(s.eof) {
      throw std::runtime_error{"music decoder did not drain"};
    }
    for(;;) {
      int status = av_read_frame(s.file, s.packet);
      if(status == AVERROR_EOF) {
        s.eof = true;
        check(avcodec_send_packet(s.codec, nullptr), "music decoder flush");
        break;
      }
      check(status, "read music packet");
      bool selected = s.packet->stream_index == s.stream;
      if(selected) {
        int sent = avcodec_send_packet(s.codec, s.packet);
        av_packet_unref(s.packet);
        check(sent, "submit music packet");
        break;
      }
      av_packet_unref(s.packet);
    }
  }
  return {};
}
struct music_stream::state {
  std::filesystem::path path;
  std::unique_ptr<audio_decoder> decoder;
  mutable std::mutex mutex;
  std::condition_variable_any ready;
  std::deque<int16_t> samples;
  bool enabled{true};
  bool paused{false};
  bool loop_has_samples{false};
  std::string failure;
  std::jthread worker;
  explicit state(std::filesystem::path p)
      : path{std::move(p)},
        decoder{std::make_unique<audio_decoder>(path)} {
    auto first = decoder->next();
    if(first.empty()) {
      throw std::runtime_error{"empty music track"};
    }
    samples.insert(samples.end(), first.begin(), first.end());
    loop_has_samples = true;
    worker = std::jthread([this](std::stop_token stop){
      try {
        while(!stop.stop_requested()) {
          {
            std::unique_lock lock{mutex};
            if(!ready.wait(lock, stop, [&]{return enabled && !paused && samples.size() < 88200;})) {
              return;
            }
          }
          auto block = decoder->next();
          if(block.empty()) {
            if(!loop_has_samples) {
              throw std::runtime_error{"empty music loop"};
            }
            decoder = std::make_unique<audio_decoder>(path);
            loop_has_samples = false;
            continue;
          }
          loop_has_samples = true;
          std::scoped_lock lock{mutex};
          samples.insert(samples.end(), block.begin(), block.end());
        }
      } catch(std::exception const &e) {
        std::scoped_lock lock{mutex};
        failure = e.what();
      }
    });
  }
};
music_stream::music_stream(std::filesystem::path const &path) : data{std::make_unique<state>(path)} {}
music_stream::~music_stream() = default;
void music_stream::enabled(bool value) {
  {
    std::scoped_lock lock{data->mutex};
    data->enabled = value;
  }
  data->ready.notify_all();
}
void music_stream::paused(bool value) {
  {
    std::scoped_lock lock{data->mutex};
    data->paused = value;
  }
  data->ready.notify_all();
}
void music_stream::read(std::span<int16_t> output) {
  std::fill(output.begin(), output.end(), 0);
  {
    std::scoped_lock lock{data->mutex};
    if(!data->enabled || data->paused) {
      return;
    }
    size_t n = std::min(output.size() & ~size_t(1), data->samples.size());
    for(size_t i{0}; i < n; ++i) {
      output[i] = data->samples.front();
      data->samples.pop_front();
    }
  }
  data->ready.notify_all();
}
auto music_stream::buffered() const->size_t {
  std::scoped_lock lock{data->mutex};
  return data->samples.size();
}
auto music_stream::error() const->std::string {
  std::scoped_lock lock{data->mutex};
  return data->failure;
}
} // namespace earthsiege2
