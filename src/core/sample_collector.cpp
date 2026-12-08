// TODO: logic of the ticket steps; these bodies only make the tests build.

#include "core/sample_collector.hpp"

namespace ef::core
{

SampleCollector::SampleCollector(Sensor& sensor, SampleRing& ring, ModuleLog& log)
    : sensor_(sensor), ring_(ring), log_(log)
{
}

Status SampleCollector::start(SensorConfig config)
{
    Status status = Status::IntegrityFailure;
    if (running_)
    {
        status = Status::InvalidArgument;
    }
    else
    {
        status = sensor_.start(config);
        if (status == Status::Ok)
        {
            running_ = true;
            first_sample_arrived_ = false;
            fault_ = SensorFault::None;
        }
    }
    return status;
}
Status SampleCollector::stop()
{
    Status status = Status::InvalidArgument;

    if (running_)
    {
        status = sensor_.stop();
    }
    return status;
}
Status SampleCollector::collect()
{
    Status status = Status::InvalidArgument;
    std::array<Sample, kReadBatch> batch{};
    std::size_t nb_samples_read = 0;
    std::size_t nb_reads_per_collect = 0;

    if (!running_)
    {
        status = Status::Ok;
    }
    else
    {
        do
        {
            status = sensor_.read(batch, nb_samples_read);

            if (!first_sample_arrived_)
            {
                first_sample_arrived_ = true;
            }

            if (status != Status::Ok)
            {
                counters_.read_errors++;
                if (fault_ == SensorFault::None)
                {
                    log_.error("Sensor read IoError");
                }
                fault_ = SensorFault::IoError;
                break;
            }
            else
            {
                if (fault_ != SensorFault::None)
                {
                    fault_ = SensorFault::None;
                    log_.info("Sensor read fault ends");
                }
            }

            nb_reads_per_collect++;
        } while ((nb_samples_read == kReadBatch) && (nb_reads_per_collect < kMaxReadsPerCollect));
    }

    return status;
}
CollectorCounters SampleCollector::counters() const
{
    return counters_;
}
SensorFault SampleCollector::fault() const
{
    return fault_;
}

} // namespace ef::core
