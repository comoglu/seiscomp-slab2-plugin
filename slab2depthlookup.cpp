/***************************************************************************
 * Copyright (C) Mustafa Comoglu                                           *
 * All rights reserved.                                                    *
 *                                                                         *
 * GNU Affero General Public License Usage                                 *
 * This file may be used under the terms of the GNU Affero                 *
 * Public License version 3.0 as published by the Free Software Foundation *
 * and appearing in the file LICENSE included in the packaging of this     *
 * file. Please review the following information to ensure the GNU Affero  *
 * Public License version 3.0 requirements will be met:                    *
 * https://www.gnu.org/licenses/agpl-3.0.html.                             *
 ***************************************************************************/


#define SEISCOMP_COMPONENT DepthLookupSlab2

#include <seiscomp/core/plugin.h>
#include <seiscomp/seismology/depthlookup.h>
#include <seiscomp/geo/feature.h>
#include <seiscomp/geo/featureset.h>
#include <seiscomp/logging/log.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>
#include <regex>
#include <string>
#include <vector>


namespace fs = std::filesystem;


namespace {


// ---------------------------------------------------------------------------
// Slab2DepthLookup
//
// Implements the Seiscomp::Seismology::DepthLookup interface using USGS
// Slab2.0 depth-contour BNA files.
//
// BNA files are expected under depths.slab2.directory, organised as:
//   <dir>/<depth_km>/<zone>.bna
// e.g. .../020/sunda.bna, .../040/sunda.bna, ...
//
// Feature name convention (must match BNA header):
//   "<zone> <depth_dir> km"  e.g.  "sunda 020 km"
//
// Config keys (all optional except directory):
//   depths.slab2.directory   — path to BNA root directory (required)
//   depths.slab2.fallback    — default depth (km) outside any slab zone [10]
//   depths.slab2.maxFallback — max depth (km) outside any slab zone [1000]
// ---------------------------------------------------------------------------

class Slab2DepthLookup : public Seiscomp::Seismology::DepthLookup {
	public:
		bool init(const Seiscomp::Config::Config &config) override {
			try {
				_slabDir = config.getString("depths.slab2.directory");
			}
			catch ( ... ) {
				SEISCOMP_ERROR("DepthLookup/Slab2: depths.slab2.directory not configured");
				return false;
			}

			try { _fallbackDepth    = config.getDouble("depths.slab2.fallback"); }
			catch ( ... ) {}

			try { _fallbackMaxDepth = config.getDouble("depths.slab2.maxFallback"); }
			catch ( ... ) {}

			return _loadFeatures();
		}

		double fetch(double lat, double lon) const override {
			double d = _lookupDepth(lat, lon);
			if ( d > 0.0 ) return d;
			SEISCOMP_DEBUG("DepthLookup/Slab2: (%.2f, %.2f) outside all zones → "
			               "fallback %.0f km", lat, lon, _fallbackDepth);
			return _fallbackDepth;
		}

		double fetchMaxDepth(double lat, double lon) const override {
			const Seiscomp::Geo::GeoCoordinate coord(lat, lon);
			for ( const auto &zone : _zones ) {
				if ( zone.levels.empty() ) continue;
				const auto &shallowest = zone.levels.back();
				for ( const auto *f : _features->features() ) {
					if ( f && f->name() == shallowest.featureName
					       && f->contains(coord) ) {
						SEISCOMP_DEBUG("DepthLookup/Slab2: (%.2f, %.2f) maxDepth → "
						               "zone '%s' %d km",
						               lat, lon, zone.name.c_str(), zone.maxDepthKm);
						return static_cast<double>(zone.maxDepthKm);
					}
				}
			}
			return _fallbackMaxDepth;
		}

	private:
		struct SlabLevel {
			int         depthKm;
			std::string featureName;
		};

		struct SlabZone {
			std::string            name;
			std::vector<SlabLevel> levels;  // sorted descending by depthKm
			int                    maxDepthKm{0};
		};

		double _lookupDepth(double lat, double lon) const {
			const Seiscomp::Geo::GeoCoordinate coord(lat, lon);
			for ( const auto &zone : _zones ) {
				for ( const auto &level : zone.levels ) {
					for ( const auto *f : _features->features() ) {
						if ( f && f->name() == level.featureName
						       && f->contains(coord) ) {
							SEISCOMP_DEBUG("DepthLookup/Slab2: (%.2f, %.2f) → "
							               "zone '%s' at %d km",
							               lat, lon, zone.name.c_str(), level.depthKm);
							return static_cast<double>(level.depthKm);
						}
					}
				}
			}
			return -1.0;
		}

		bool _loadFeatures() {
			if ( !fs::is_directory(_slabDir) ) {
				SEISCOMP_ERROR("DepthLookup/Slab2: directory not found: %s",
				               _slabDir.c_str());
				return false;
			}

			_features = std::make_unique<Seiscomp::Geo::GeoFeatureSet>();

			std::map<std::string, SlabZone> zoneMap;
			std::vector<fs::path> depthDirs;

			for ( const auto &entry : fs::directory_iterator(_slabDir) ) {
				if ( entry.is_directory() )
					depthDirs.push_back(entry.path());
			}
			std::sort(depthDirs.begin(), depthDirs.end());

			const std::regex bnaPattern(R"(^(.+)\.bna$)");
			size_t totalLoaded = 0;

			for ( const auto &depthDir : depthDirs ) {
				const std::string dirName = depthDir.filename().string();
				int depthKm = 0;
				try { depthKm = std::stoi(dirName); }
				catch ( ... ) { continue; }

				for ( const auto &entry : fs::directory_iterator(depthDir) ) {
					if ( !entry.is_regular_file() ) continue;
					std::string fname = entry.path().filename().string();
					std::smatch m;
					if ( !std::regex_match(fname, m, bnaPattern) ) continue;

					const std::string zoneName    = m[1].str();
					const std::string featureName = zoneName + " " + dirName + " km";

					if ( _features->readFile(entry.path().string(), nullptr) >= 0 ) {
						zoneMap[zoneName].name = zoneName;
						zoneMap[zoneName].levels.push_back({depthKm, featureName});
						if ( depthKm > zoneMap[zoneName].maxDepthKm )
							zoneMap[zoneName].maxDepthKm = depthKm;
						++totalLoaded;
					}
				}
			}

			if ( totalLoaded == 0 ) {
				SEISCOMP_ERROR("DepthLookup/Slab2: no BNA files loaded from %s",
				               _slabDir.c_str());
				return false;
			}

			for ( auto &[name, zone] : zoneMap ) {
				std::sort(zone.levels.begin(), zone.levels.end(),
				          [](const SlabLevel &a, const SlabLevel &b) {
				              return a.depthKm > b.depthKm;
				          });
				_zones.push_back(std::move(zone));
			}

			SEISCOMP_INFO("DepthLookup/Slab2: loaded %zu BNA files across "
			              "%zu zones from %s",
			              totalLoaded, _zones.size(), _slabDir.c_str());
			return true;
		}

		std::string                                      _slabDir;
		double                                           _fallbackDepth{10.0};
		double                                           _fallbackMaxDepth{1000.0};
		std::vector<SlabZone>                            _zones;
		std::unique_ptr<Seiscomp::Geo::GeoFeatureSet>    _features;
};


} // anonymous namespace


REGISTER_DEPTH_LOOKUP(Slab2DepthLookup, "Slab2");


ADD_SC_PLUGIN(
	"Slab2 depth-lookup backend using USGS Slab2.0 depth-contour BNA files",
	"comoglu@gmail.com",
	1, 0, 0
)
