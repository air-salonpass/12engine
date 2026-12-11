#include "ModelResourceManager.h"

#include <filesystem>
#include <chrono>
#include <fstream>

void model_resource_manager12::initialize(std::shared_ptr<directx12_device> device)
{
	device_ = std::move(device);
    profile_ = GetEnvironmentVariableW(L"JISAKU_LOAD_PROFILE", nullptr, 0) != 0;
}

std::string model_resource_manager12::normalized_path(const std::string& filename)
{
	if (filename.empty()) return {};
	const std::filesystem::path source(filename);
	// 日本語を含む作業フォルダをANSI文字列の絶対パスへ変換すると'?'へ欠損する。
	// Project内AssetはASCIIの相対パスを維持し、同一性だけlexically_normalで揃える。
	if (source.is_relative()) return source.lexically_normal().string();
	try
	{
		return std::filesystem::weakly_canonical(source).string();
	}
	catch (...)
	{
		return source.lexically_normal().string();
	}
}

void model_resource_manager12::insert_loaded(const std::string& filename, std::shared_ptr<gltf_model12> model)
{
	if (!model) return;
	const std::string key = normalized_path(filename);
	resources_[key] = std::move(model);
	queued_.erase(key);
}

bool model_resource_manager12::request(const std::string& filename)
{
	const std::string key = normalized_path(filename);
	if (!device_ || key.empty() || resources_.find(key) != resources_.end() || queued_.find(key) != queued_.end()) return false;
	queued_.insert(key);
	requests_.push_back(key);
	launch_next();
	return true;
}

void model_resource_manager12::launch_next()
{
    // PERF_ASSET_WORKERS CPU解析を最大2本に絞る 展開中のメモリと編集へのCPU負荷を抑える
    for (auto& worker : workers_) {
        if (requests_.empty() || in_flight_ == workers_.size()) break;
        const auto filename = requests_.front();
        const auto device = device_;
        if (!worker.submit([this, device, filename] {
            const auto start = std::chrono::steady_clock::now();
            completed_load result;
            result.filename = filename;
            try {
                result.model = std::make_shared<gltf_model12>(device);
                if (!result.model->load(filename)) {
                    result.error = result.model->error();
                    result.model.reset();
                }
            }
            catch (const std::exception& exception) {
                result.error = exception.what();
                result.model.reset();
            }
            catch (...) {
                result.error = u8"モデル読み込み中に不明なエラーが発生しました";
                result.model.reset();
            }
            result.worker_ms = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - start).count();
            std::lock_guard<std::mutex> lock(completed_mutex_);
            completed_.push_back(std::move(result));
        })) continue;
        // submitが不成立の要求は残し 次のフレームで再試行する
        requests_.pop_front();
        ++in_flight_;
    }
}

std::vector<std::string> model_resource_manager12::update()
{
	std::deque<completed_load> ready;
	{
		std::lock_guard<std::mutex> lock(completed_mutex_);
		ready.swap(completed_);
	}
	std::vector<std::string> loaded;
	in_flight_ -= ready.size();
	for (completed_load& result : ready)
    {
        if (profile_) {
            std::ofstream log("load-profile.tsv", std::ios::app);
            log << "asset\t" << (result.model ? "ok" : "error") << '\t'
                << result.worker_ms << '\t' << result.filename << '\n';
        }
		queued_.erase(result.filename);
		if (result.model)
		{
			resources_[result.filename] = std::move(result.model);
			loaded.push_back(result.filename);
			last_error_.clear();
		}
		else last_error_ = result.error.empty() ? "モデルの読込みに失敗しました。" : result.error;
	}
	launch_next();
	return loaded;
}

std::shared_ptr<gltf_model12> model_resource_manager12::find(const std::string& filename) const
{
	const auto found = resources_.find(normalized_path(filename));
	return found == resources_.end() ? nullptr : found->second;
}

void model_resource_manager12::stop()
{
	for (auto& worker : workers_) worker.stop();
    in_flight_ = 0;
    completed_.clear();
	requests_.clear();
}
