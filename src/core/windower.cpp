// TODO: logic of the ticket steps; these bodies only make the tests build.

#include "core/windower.hpp"

namespace
{
constexpr std::uint64_t kMicrosecondsPerSecond = 1'000'000;
};

namespace ef::core
{

Windower::Windower(SampleRing& ring) : ring_(ring) {}

Status Windower::start(WindowConfig config, std::uint32_t frequency_hz,
                       std::chrono::microseconds start_us)
{
    Status status = Status::IntegrityFailure;
    if ((config.length == 0) || (config.length > kMaxWindowLength) || (config.hop == 0) ||
        (config.hop > config.length) || (frequency_hz == 0))
    {
        status = Status::InvalidArgument;
    }
    else
    {
        ring_.discard_all();
        config_ = config;
        frequency_hz_ = frequency_hz;
        start_us_ = start_us;
        running_ = true;
        reference_set_ = false;

        status = Status::Ok;
    }

    return status;
}

void Windower::stop()
{
    if (running_)
    {
        running_ = false;
    }
}

Status Windower::next_window(std::span<Sample> window, WindowInfo& info, bool& ready)
{
    Status status = Status::IntegrityFailure;

    ready = false;

    if (!running_)
    {
        status = Status::Ok;
    }
    else if (window.size() < config_.length)
    {
        status = Status::InvalidArgument;
    }
    else if (ring_.size() < config_.length)
    {
        status = Status::Ok;
    }
    else
    {
        for (std::uint32_t cpt = 0; cpt < config_.length; ++cpt)
        {
            BufferedSample batch = ring_.peek(cpt);
            window[cpt] = to_sample(batch);
        }

        // récupération du seq_num de référence au 1er passage après le start
        if (!reference_set_)
        {
            reference_set_ = true;
            reference_seq_num_ = window[0].seq_num;
        }

        // remplissage information sur la fenêtre

        //  récupération du 1er seq_num de la fenêtre
        info.first_seq = window[0].seq_num;

        // lost samples
        info.lost_samples =
            (window[config_.length - 1].seq_num - info.first_seq + 1) - config_.length;

        // window end (time in us)
        info.end_us = static_cast<std::uint64_t>(start_us_.count()) +
                      ((window[config_.length - 1].seq_num - reference_seq_num_ + 1) *
                       kMicrosecondsPerSecond / frequency_hz_);

        // on retire les echantillons qui font l'overlap de la fenêtre
        ring_.discard(config_.hop);

        ready = true;
        status = Status::Ok;
    }
    return status;
}

bool Windower::running() const
{
    return running_;
}

} // namespace ef::core
