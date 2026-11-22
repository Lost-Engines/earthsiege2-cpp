#include "movie.h"
#include <bit>
#include <stdexcept>
#include <string>
#include <utility>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/error.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}
namespace earthsiege2 {
namespace {
void check(int result, char const *operation) {
  if(result < 0) {
    char message[AV_ERROR_MAX_STRING_SIZE]{};
    av_strerror(result, message, sizeof message);
    throw std::runtime_error{std::string{operation} + ": " + message};
  }
}
} // anonymous namespace
struct movie_decoder::state {
  AVFormatContext *file{nullptr};
  AVCodecContext *video{nullptr};
  AVCodecContext *audio{nullptr};
  AVPacket *packet{av_packet_alloc()};
  AVFrame *frame{av_frame_alloc()};
  AVFrame *sound{av_frame_alloc()};
  SwsContext *scaler{nullptr};
  SwrContext *resampler{nullptr};
  int video_stream{-1};
  int audio_stream{-1};
  int w{0};
  int h{0};
  bool eof{false};
  int64_t frame_count{0};
  double timestamp{0.0};
  double frame_duration{1.0 / 15};
  std::vector<uint32_t> rgba;
  std::vector<uint8_t> rgb;
  std::vector<int16_t> samples;
  ~state() {
    sws_freeContext(scaler);
    swr_free(&resampler);
    av_frame_free(&sound);
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&video);
    avcodec_free_context(&audio);
    avformat_close_input(&file);
  }
  auto open_codec(int index)->AVCodecContext * {
    auto parameters = file->streams[index]->codecpar;
    auto codec = avcodec_find_decoder(parameters->codec_id);
    if(!codec) {
      throw std::runtime_error{"unsupported AVI codec"};
    }
    AVCodecContext *context = avcodec_alloc_context3(codec);
    if(!context) {
      throw std::bad_alloc{};
    }
    try {
      check(avcodec_parameters_to_context(context, parameters), "AVI stream parameters");
      check(avcodec_open2(context, codec, nullptr), "AVI decoder");
    } catch(...) {
      avcodec_free_context(&context);
      throw;
    }
    return context;
  }
  void drain_audio() {
    for(;;) {
      int status = avcodec_receive_frame(audio, sound);
      if(status == AVERROR(EAGAIN) || status == AVERROR_EOF) {
        break;
      }
      check(status, "AVI audio frame");
      if(!resampler) {
        AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
        check(swr_alloc_set_opts2(&resampler, &stereo, AV_SAMPLE_FMT_S16, 44100, &sound->ch_layout,
                                  static_cast<AVSampleFormat>(sound->format), sound->sample_rate, 0, nullptr),
              "AVI audio conversion");
        check(swr_init(resampler), "AVI audio conversion setup");
      }
      int capacity = swr_get_out_samples(resampler, sound->nb_samples);
      size_t start = samples.size();
      samples.resize(start + size_t(capacity) * 2);
      uint8_t *output = reinterpret_cast<uint8_t *>(samples.data() + start);
      int count = swr_convert(resampler, &output, capacity,
                              const_cast<uint8_t const * *>(sound->extended_data), sound->nb_samples);
      check(count, "AVI audio conversion");
      samples.resize(start + size_t(count) * 2);
      av_frame_unref(sound);
    }
  }
  void finish_audio() {
    if(!audio) {
      return;
    }
    check(avcodec_send_packet(audio, nullptr), "AVI audio flush");
    drain_audio();
    if(resampler) {
      for(;;) {
        int capacity = swr_get_out_samples(resampler, 0);
        if(capacity <= 0) {
          break;
        }
        size_t start = samples.size();
        samples.resize(start + size_t(capacity) * 2);
        uint8_t *output = reinterpret_cast<uint8_t *>(samples.data() + start);
        int count = swr_convert(resampler, &output, capacity, nullptr, 0);
        check(count, "AVI audio tail");
        samples.resize(start + size_t(count) * 2);
        if(!count) {
          break;
        }
      }
    }
  }
};
movie_decoder::movie_decoder(std::filesystem::path const &path) : data{std::make_unique<state>()} {
  auto &s{*data};
  if(!s.packet || !s.frame || !s.sound) {
    throw std::bad_alloc{};
  }
  check(avformat_open_input(&s.file, path.string().c_str(), nullptr, nullptr), "open AVI");
  check(avformat_find_stream_info(s.file, nullptr), "AVI stream information");
  // Some original movies carry a second AASC stream. The authored primary stream is first.
  for(unsigned i{0}; i < s.file->nb_streams; ++i) {
    auto type = s.file->streams[i]->codecpar->codec_type;
    if(type == AVMEDIA_TYPE_VIDEO && s.video_stream < 0) {
      s.video_stream = int(i);
    }
    if(type == AVMEDIA_TYPE_AUDIO && s.audio_stream < 0) {
      s.audio_stream = int(i);
    }
  }
  if(s.video_stream < 0) {
    throw std::runtime_error{"AVI has no video stream"};
  }
  s.video = s.open_codec(s.video_stream);
  if(s.audio_stream >= 0) {
    s.audio = s.open_codec(s.audio_stream);
  }
  auto rate = av_guess_frame_rate(s.file, s.file->streams[s.video_stream], nullptr);
  if(rate.num > 0 && rate.den > 0) {
    s.frame_duration = av_q2d(av_inv_q(rate));
  }
}
movie_decoder::~movie_decoder() = default;
auto movie_decoder::next()->bool {
  auto &s{*data};
  for(;;) {
    int status = avcodec_receive_frame(s.video, s.frame);
    if(status == AVERROR_EOF) {
      return false;
    }
    if(status != AVERROR(EAGAIN)) {
      check(status, "AVI video frame");
      s.w = s.frame->width;
      s.h = s.frame->height;
      if(s.w <= 0 || s.h <= 0 || s.w > 4096 || s.h > 4096) {
        throw std::runtime_error{"invalid AVI dimensions"};
      }
      // Decode through the same RGB24 path as the analysis's lossless exports.
      // Some YUV converters round their packed 24- and 32-bit destinations differently.
      s.scaler = sws_getCachedContext(s.scaler, s.w, s.h, static_cast<AVPixelFormat>(s.frame->format), s.w,
                                      s.h, AV_PIX_FMT_RGB24, SWS_BICUBIC, nullptr, nullptr, nullptr);
      if(!s.scaler) {
        throw std::runtime_error{"AVI colour conversion setup failed"};
      }
      s.rgba.resize(size_t(s.w) * s.h);
      s.rgb.resize(size_t(s.w) * s.h * 3);
      uint8_t *output = s.rgb.data();
      int stride = s.w * 3;
      check(sws_scale(s.scaler, s.frame->data, s.frame->linesize, 0, s.h, &output, &stride),
            "AVI colour conversion");
      for(size_t i{0}; i < s.rgba.size(); ++i) {
        s.rgba[i] = 0xff000000u | (uint32_t(s.rgb[i * 3]) << 16) | (uint32_t(s.rgb[i * 3 + 1]) << 8) |
                    s.rgb[i * 3 + 2];
      }
      auto stream = s.file->streams[s.video_stream];
      s.timestamp = s.frame->best_effort_timestamp == AV_NOPTS_VALUE
                        ? s.frame_count * s.frame_duration
                        : (s.frame->best_effort_timestamp -
                           (stream->start_time == AV_NOPTS_VALUE ? 0 : stream->start_time)) *
                              av_q2d(stream->time_base);
      ++s.frame_count;
      av_frame_unref(s.frame);
      return true;
    }
    if(s.eof) {
      return false;
    }
    for(;;) {
      int result = av_read_frame(s.file, s.packet);
      if(result == AVERROR_EOF) {
        s.eof = true;
        s.finish_audio();
        check(avcodec_send_packet(s.video, nullptr), "AVI video flush");
        break;
      }
      check(result, "AVI packet");
      int stream = s.packet->stream_index;
      if(stream == s.video_stream) {
        result = avcodec_send_packet(s.video, s.packet);
        av_packet_unref(s.packet);
        check(result, "AVI video packet");
        break;
      }
      if(stream == s.audio_stream) {
        result = avcodec_send_packet(s.audio, s.packet);
        av_packet_unref(s.packet);
        check(result, "AVI audio packet");
        s.drain_audio();
      } else {
        av_packet_unref(s.packet);
      }
    }
  }
}
auto movie_decoder::width() const->int {
  return data->w;
}
auto movie_decoder::height() const->int {
  return data->h;
}
auto movie_decoder::time() const->double {
  return data->timestamp;
}
auto movie_decoder::duration() const->double {
  return data->frame_duration;
}
auto movie_decoder::pixels() const->std::span<uint32_t const> {
  return data->rgba;
}
auto movie_decoder::take_audio()->std::vector<int16_t> {
  return std::exchange(data->samples, {});
}
} // namespace earthsiege2
