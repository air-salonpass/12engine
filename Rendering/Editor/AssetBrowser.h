#pragma once
#include <filesystem>
#include <future>
#include <chrono>
#include <cctype>
#include <chrono>
#include <cctype>
#include <set>
#include <vector>
#include <algorithm>

// 対応Assetを含まないフォルダーを背景走査で隠す描画中の再帰検索でEditorを止めない
class editor_asset_browser
{
    struct result {std::filesystem::path directory;std::vector<std::filesystem::path> entries;};
    std::future<result> job_;
    std::filesystem::path requested_;
    std::vector<std::filesystem::path> entries_;
    bool dirty_=true;
public:
    void refresh(){dirty_=true;}
    static bool supported(const std::filesystem::path& p,const std::set<std::string>& extensions){
        std::string ext=p.extension().string();std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return char(std::tolower(c));});return extensions.count(ext)!=0;
    }
    const std::vector<std::filesystem::path>& list(const std::filesystem::path& directory,std::set<std::string> extensions)
    {
        if(directory!=requested_){requested_=directory;entries_.clear();dirty_=true;}
        if(job_.valid() && job_.wait_for(std::chrono::seconds(0))==std::future_status::ready){
            auto r=job_.get();if(r.directory==requested_)entries_=std::move(r.entries);
        }
        if(dirty_&&!job_.valid()){
            dirty_=false;const auto path=requested_;
            job_=std::async(std::launch::async,[path,extensions]{
                result r;r.directory=path;std::error_code error;
                for(std::filesystem::directory_iterator it(path,error),end;!error&&it!=end;it.increment(error)){
                    if(it->is_symlink(error))continue;
                    if(it->is_directory(error)){
                        const auto name=it->path().filename().string();if(name==".git"||name==".vs"||name=="Build"||name=="tmp"||name=="x64")continue;
                        unsigned budget=20000;bool usable=false;
                        std::error_code nested_error;
                        for(std::filesystem::recursive_directory_iterator sub(it->path(),std::filesystem::directory_options::skip_permission_denied,nested_error),stop;
                            !nested_error&&sub!=stop&&budget--;sub.increment(nested_error)){
                            if(sub->is_symlink(nested_error)){sub.disable_recursion_pending();continue;}
                            if(sub->is_directory(nested_error)){
                                const auto n=sub->path().filename().string();if(n==".git"||n==".vs"||n=="Build"||n=="tmp"||n=="x64")sub.disable_recursion_pending();
                            }else if(supported(sub->path(),extensions)){usable=true;break;}
                        }
                        if(usable)r.entries.push_back(it->path());
                    }else if(supported(it->path(),extensions))r.entries.push_back(it->path());
                }
                std::sort(r.entries.begin(),r.entries.end(),[](const auto& a,const auto& b){
                    std::error_code ec;bool ad=std::filesystem::is_directory(a,ec),bd=std::filesystem::is_directory(b,ec);return ad!=bd?ad:a.filename()<b.filename();});
                return r;
            });
        }
        return entries_;
    }
};
