#pragma once
#include <assert.h>
#include <deque>
#include <queue>
#include <fishnet/Graph.hpp>
#include <fishnet/FunctionalConcepts.hpp>
#include "ClusterAlgorithm.hpp"

namespace fishnet {

template<typename T>
class DBSCAN {
private:
    double eps;
    size_t minPts;
    fishnet::util::BiFunction_t<T,T,double> distanceFunction;

    template<fishnet::graph::Graph GraphType>
    void expandCluster(const GraphType & graph, 
            const typename GraphType::node_type & point,
            fishnet::util::range_of<typename GraphType::node_type> auto neighbors,
            int clusterID,
            std::unordered_map<typename GraphType::node_type, int>& labels) 
    {
        // explicitly deque-backed: push_back keeps references to existing elements valid, which the loop below relies on
        std::queue<typename GraphType::node_type, std::deque<typename GraphType::node_type>> toProcess;
        labels[point] = clusterID;
        // label nodes when they are queued, so each node is queued (and copied) at most once
        auto enqueue = [&](const auto & neighbor) {
            auto it = labels.find(neighbor);
            if (it == labels.end()) {
                labels.emplace(neighbor, clusterID);
                toProcess.push(neighbor);
            } else if (it->second == -1) {
                // noise becomes a border point; it was labelled noise because it is no core point, so it is not expanded
                it->second = clusterID;
            }
        };
        for (const auto& neighbor : neighbors) {
            enqueue(neighbor);
        }
        while (!toProcess.empty()) {
            const auto & current = toProcess.front(); // stays valid while enqueue pushes, popped after its last use
            auto neighborNeighbors = regionQuery(graph, current);
            if (isCorePoint(neighborNeighbors)) {
                for (const auto& newNeighbor : neighborNeighbors) {
                    enqueue(newNeighbor);
                }
            }
            toProcess.pop();
        }
    }

    template<fishnet::graph::Graph GraphType>
    auto regionQuery(const GraphType & graph, const typename GraphType::node_type & point) {
        return graph.getNeighbours(point) | std::views::filter([&](const auto & neighbor) {
            return distanceFunction(point, neighbor) <= eps;
        });
    }

    /**
     * @brief Checks if a region query result contains at least minPts neighbours.
     * Stops counting at minPts, so a core point does not evaluate all distances twice (once for counting, once for iterating)
     */
    bool isCorePoint(std::ranges::input_range auto & neighbors) const {
        size_t count = 0;
        for ([[maybe_unused]] auto && neighbor : neighbors) {
            if (++count >= minPts)
                return true; // return before advancing, which would evaluate the distance to the next neighbour
        }
        return false;
    }

public:
    DBSCAN(double eps, size_t minPts, fishnet::util::BiFunction<T,T,double> auto && distanceFunction) 
        : eps(eps), minPts(minPts), distanceFunction(std::forward<fishnet::util::BiFunction_t<T,T,double>>(distanceFunction)) {
        assert(eps > 0 && "Epsilon must be positive");
        assert(minPts > 0 && "Minimum Points per Cluster must be positive");
    }

    ClusterResult<T> operator()(fishnet::graph::Graph auto const & graph) {
        return cluster(graph);
    }

    using node_type = T;

    auto cluster(fishnet::graph::Graph auto const & graph) {
        using G = typename std::decay_t<decltype(graph)>::node_type;
        int clusterID = 0;
        std::unordered_map<G, int> labels;
        for (const auto& node : graph.getNodes()) {
            if(labels.contains(node)) {
                continue;
            }
            auto neighbors = regionQuery(graph, node);
            if (not isCorePoint(neighbors)) {
                labels[node] = -1;
                continue;
            } 
            expandCluster(graph, node, neighbors, clusterID, labels);
            clusterID++;
        }
        ClusterResult<G> result;
        result.clusters.resize(clusterID);
        // extract node handles to move the keys out of the map (moving from pair.first would copy, since keys are const)
        while (!labels.empty()) {
            auto handle = labels.extract(labels.begin());
            if (handle.mapped() == -1) {
                result.noise.push_back(std::move(handle.key()));
            } else {
                result.clusters[handle.mapped()].push_back(std::move(handle.key()));
            }
        }
        return result;
    }
};

static_assert(ClusterAlgorithm<DBSCAN<int>, fishnet::graph::UndirectedGraph<int>>);

} // namespace fishnet