// include/util/min_heap.h
//
// YOU IMPLEMENT (this whole file; it is a template, so the code lives in the
// header). Spec §4.1.

#pragma once
#include <algorithm>
#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

template <typename T, typename Less = std::less<T>>
class MinHeap {
public:
    explicit MinHeap(Less less = Less()) : less_(std::move(less)) {}

    // Adds value. O(log n).
    void push(T value) {
        data_.push_back(std::move(value));
        sift_up(data_.size() - 1);
    }

    // The smallest element. Throws std::out_of_range if empty. O(1).
    const T& top() const {
        if (data_.empty()) {
            throw std::out_of_range("data_ is empty");
        }

        return data_[0];
    }



    T pop() {
        if (data_.empty()){
            throw std::out_of_range("data_ is empty");
        } else {
            T result = std::move(data_[0]);

            if (data_.size() > 1){
                data_[0] = std::move(data_.back());
            }

            data_.pop_back();
            if (!data_.empty()){
                sift_down(0);
            }
            return result;
        }
        
    }

    std::size_t size() const noexcept { return data_.size(); }
    bool        empty() const noexcept { return data_.empty(); }
    void        clear() noexcept { data_.clear(); }

private:


    void sift_up(std::size_t i) {
        while (i > 0) {

            std::size_t p = (i - 1) / 2;

            if (!less_(data_[i], data_[p])){
                break;
            }

            std::swap(data_[p], data_[i]);
            i = p;
        }
    }

    void sift_down(std::size_t i) {
        while ((2*i + 1) < data_.size()) {
            std::size_t c = 2 * i + 1;
            
            if (c + 1 < data_.size() && less_(data_[c + 1], data_[c])){
                c++;
            }
            if (!less_(data_[c], data_[i])){
                break;
            }
            std::swap(data_[i], data_[c]);
            i = c;
        }
    }

    std::vector<T> data_;
    Less           less_;
};


template <typename T, typename Less = std::less<T>>
std::vector<T> top_k(const std::vector<T>& items, std::size_t k, Less less = Less()) {
    if(k == 0){
        return {};
    } else {
        MinHeap<T, Less> heap(less);
        for(const auto& item : items){
            if(heap.size() < k){
                heap.push(item);
                continue;
            }

            if(!less(heap.top(), item)){
                continue;
            }

            heap.pop();
            heap.push(item);
    }

    std::vector<T> result;
    while(!heap.empty()){
        result.push_back(heap.pop());
    }

    std::reverse(result.begin(), result.end());
    return result;
    }

    
}
