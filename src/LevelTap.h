// src/LevelTap.h
// Retro Soundboard: measures what the soundboard hands to TeamSpeak, for the level meter

#pragma once

#include <algorithm>
#include <climits>
#include <cstdlib>
#include <mutex>
#include <vector>

class LevelTap
{
  public:
	static constexpr int kBlockFrames = 480; // 10 ms

	struct Block
	{
		float peak = 0.0f; // 0..1
		float meanSquare = 0.0f; // 0..1
		bool clipped = false;
	};

	/** Audio thread */
	void write(const short* samples, int count, int channels)
	{
		if (count <= 0 || channels <= 0)
			return;
		std::lock_guard<std::mutex> lock(m_mutex);
		for (int i = 0; i < count; i++)
		{
			for (int c = 0; c < channels; c++)
			{
				const int v = std::abs(int(samples[i * channels + c]));
				m_peak = std::max(m_peak, v);
				m_sum += double(v) * v;
				// one sample at the limit can be chance, a row of them is cut off
				m_run = v >= SHRT_MAX ? m_run + 1 : 0;
				if (m_run >= 2)
					m_clipped = true;
			}
			if (++m_frames < kBlockFrames)
				continue;
			Block b;
			b.peak = float(m_peak) / 32768.0f;
			b.meanSquare = float(m_sum / (double(m_frames) * channels) / (32768.0 * 32768.0));
			b.clipped = m_clipped;
			if (m_blocks.size() >= 200) // nobody is looking
				m_blocks.erase(m_blocks.begin(), m_blocks.begin() + 100);
			m_blocks.push_back(b);
			m_frames = 0;
			m_peak = 0;
			m_sum = 0.0;
			m_clipped = false;
		}
	}

	/** Everything measured since the last call */
	std::vector<Block> take()
	{
		std::vector<Block> out;
		std::lock_guard<std::mutex> lock(m_mutex);
		out.swap(m_blocks);
		return out;
	}

  private:
	std::mutex m_mutex;
	std::vector<Block> m_blocks;
	int m_frames = 0;
	int m_peak = 0;
	int m_run = 0;
	double m_sum = 0.0;
	bool m_clipped = false;
};
