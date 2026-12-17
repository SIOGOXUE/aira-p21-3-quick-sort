// Standalone benchmark for INSERTION_SORT_THRESHOLD.
//
// Build:
//   g++ -std=c++17 -O2 -DNDEBUG -I. bench/threshold_benchmark.cpp -o threshold_benchmark
//
// Run:
//   ./threshold_benchmark [--output PREFIX] [--quick]
//
// The program measures sort() from sort.hpp with different threshold values on
// a set of element types, data patterns and array sizes. Only per-case CSV
// files are written, using PREFIX (defaults to "threshold_benchmark"):
//
//   PREFIX_cases_<element_type>_<pattern>.csv
//                              one file per (element_type, pattern), one row per
//                              (size, threshold)
//
// The threshold column value 0 is a special benchmark mode: quick sort only,
// without insertion sort. It is implemented in this file using partition_()
// from sort.hpp, so sort.hpp itself is not modified.
//
// PREFIX_cases_<element_type>_<pattern>.csv columns:
//   element_type, pattern, size, threshold, repeats,
//   min_ms, median_ms, mean_ms, max_ms, stddev_ms
//
// The recommended threshold printed to stdout is the one with the minimum
// total sorting time (sum of min_ms over all cases).

#include "sort.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <numeric>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace
{
    using Clock = std::chrono::steady_clock;

    std::uint64_t g_sink = 0;

    enum class Pattern
    {
        Random,
        Sorted,
        Reversed,
        AllEqual,
        FewUnique,
        OrganPipe,
    };

    const Pattern ALL_PATTERNS[] = {
        Pattern::Random,
        Pattern::Sorted,
        Pattern::Reversed,
        Pattern::AllEqual,
        Pattern::FewUnique,
        Pattern::OrganPipe,
    };

    const char* patternName( Pattern pattern )
    {
        switch ( pattern )
        {
        case Pattern::Random: return "random";
        case Pattern::Sorted: return "sorted";
        case Pattern::Reversed: return "reversed";
        case Pattern::AllEqual: return "all_equal";
        case Pattern::FewUnique: return "few_unique";
        case Pattern::OrganPipe: return "organ_pipe";
        }

        return "unknown";
    }

    std::uint32_t makeSeed( int typeTag, Pattern pattern, int size )
    {
        std::uint32_t hash = 2166136261u;
        hash = ( hash ^ static_cast<std::uint32_t>( typeTag ) ) * 16777619u;
        hash = ( hash ^ static_cast<std::uint32_t>( pattern ) ) * 16777619u;
        hash = ( hash ^ static_cast<std::uint32_t>( size ) ) * 16777619u;
        return hash;
    }

    std::uint64_t hashValue( int value )
    {
        return static_cast<std::uint64_t>( static_cast<std::uint32_t>( value ) );
    }

    std::uint64_t hashValue( const std::string& value )
    {
        std::uint64_t hash = 1469598103934665603ull;
        for ( unsigned char symbol : value )
        {
            hash ^= symbol;
            hash *= 1099511628211ull;
        }
        return hash ^ ( static_cast<std::uint64_t>( value.size() ) << 32 );
    }

    template< typename T >
    std::uint64_t hashSequence( const std::vector<T>& values )
    {
        std::uint64_t hash = 1469598103934665603ull;
        for ( const T& value : values )
        {
            hash ^= hashValue( value );
            hash *= 1099511628211ull;
        }
        return hash;
    }

    template< typename T >
    struct DataFactory;

    template<>
    struct DataFactory<int>
    {
        static std::vector<int> make( int size, Pattern pattern, std::uint32_t seed )
        {
            std::mt19937 generator( seed );
            std::uniform_int_distribution<int> distribution( -1000000, 1000000 );

            std::vector<int> values( static_cast<std::size_t>( size ) );

            switch ( pattern )
            {
            case Pattern::Random:
                for ( int& value : values )
                    value = distribution( generator );
                break;

            case Pattern::Sorted:
                std::iota( values.begin(), values.end(), 0 );
                break;

            case Pattern::Reversed:
                std::iota( values.rbegin(), values.rend(), 0 );
                break;

            case Pattern::AllEqual:
                std::fill( values.begin(), values.end(), 42 );
                break;

            case Pattern::FewUnique:
                for ( int& value : values )
                    value = static_cast<int>( generator() % 8 );
                break;

            case Pattern::OrganPipe:
            {
                std::vector<int> pipe;
                pipe.reserve( values.size() );

                const int half = size / 2;
                for ( int i = 0; i <= half; ++i )
                    pipe.push_back( i );
                for ( int i = half - 1; i >= 0; --i )
                    pipe.push_back( i );

                pipe.resize( static_cast<std::size_t>( size ) );
                values.swap( pipe );
                break;
            }
            }

            return values;
        }
    };

    template<>
    struct DataFactory<std::string>
    {
        static std::string randomWord( std::mt19937& generator )
        {
            const int length = 6 + static_cast<int>( generator() % 9 );

            std::string word( static_cast<std::size_t>( length ), 'a' );
            for ( char& symbol : word )
                symbol = static_cast<char>( 'a' + generator() % 26 );
            return word;
        }

        static std::vector<std::string> make( int size, Pattern pattern, std::uint32_t seed )
        {
            std::mt19937 generator( seed );

            std::vector<std::string> values;
            values.reserve( static_cast<std::size_t>( size ) );
            for ( int i = 0; i < size; ++i )
                values.push_back( randomWord( generator ) );

            switch ( pattern )
            {
            case Pattern::Random:
                break;

            case Pattern::Sorted:
                std::sort( values.begin(), values.end() );
                break;

            case Pattern::Reversed:
                std::sort( values.begin(), values.end(), std::greater<std::string>() );
                break;

            case Pattern::AllEqual:
                std::fill( values.begin(), values.end(), std::string( "constant" ) );
                break;

            case Pattern::FewUnique:
            {
                std::vector<std::string> alphabet;
                alphabet.reserve( 8 );
                for ( int i = 0; i < 8; ++i )
                    alphabet.push_back( randomWord( generator ) );

                for ( std::string& value : values )
                    value = alphabet[ generator() % alphabet.size() ];
                break;
            }

            case Pattern::OrganPipe:
            {
                std::sort( values.begin(), values.end() );

                std::vector<std::string> pipe;
                pipe.reserve( values.size() );

                const int half = size / 2;
                for ( int i = 0; i <= half; ++i )
                    pipe.push_back( values[ static_cast<std::size_t>( i ) ] );
                for ( int i = half - 1; i >= 0; --i )
                    pipe.push_back( values[ static_cast<std::size_t>( i ) ] );

                pipe.resize( static_cast<std::size_t>( size ) );
                values.swap( pipe );
                break;
            }
            }

            return values;
        }
    };

    struct TimingStats
    {
        double minMs = 0.0;
        double medianMs = 0.0;
        double meanMs = 0.0;
        double maxMs = 0.0;
        double stddevMs = 0.0;
    };

    TimingStats summarize( std::vector<double> times )
    {
        std::sort( times.begin(), times.end() );

        TimingStats stats;
        stats.minMs = times.front();
        stats.maxMs = times.back();

        const std::size_t count = times.size();
        if ( count % 2 == 1 )
            stats.medianMs = times[count / 2];
        else
            stats.medianMs = ( times[count / 2 - 1] + times[count / 2] ) / 2.0;

        stats.meanMs = std::accumulate( times.begin(), times.end(), 0.0 ) / static_cast<double>( count );

        double sumSquares = 0.0;
        for ( double time : times )
            sumSquares += ( time - stats.meanMs ) * ( time - stats.meanMs );
        stats.stddevMs = std::sqrt( sumSquares / static_cast<double>( count ) );

        return stats;
    }

    // Pure quick sort for the benchmark's "no insertion sort" case
    // (threshold 0). partition_() from sort.hpp is valid for ranges of at
    // least three elements, so ranges of one or two elements are finished
    // directly.
    template< typename T, typename Compare >
    void quickSortOnly( T* first, T* last, const Compare& comp )
    {
        while ( last - first > 2 )
        {
            T* pivot = partition_( first, last, comp );
            const std::ptrdiff_t leftSize = pivot - first;
            const std::ptrdiff_t rightSize = last - pivot;

            if ( leftSize < rightSize )
            {
                quickSortOnly( first, pivot, comp );
                first = pivot;
            }
            else
            {
                quickSortOnly( pivot, last, comp );
                last = pivot;
            }
        }

        if ( last - first == 2 && comp( *( first + 1 ), *first ) )
            std::swap( *first, *( first + 1 ) );
    }

    template< typename T, typename Compare >
    void runSort( T* first, T* last, const Compare& comp, int threshold )
    {
        if ( threshold == 0 )
        {
            quickSortOnly( first, last, comp );
            return;
        }

        INSERTION_SORT_THRESHOLD = threshold;
        sort( first, last, comp );
    }

    struct CaseResult
    {
        std::string typeName;
        std::string patternName;
        int size = 0;
        int repeats = 0;
        std::vector<int> thresholds;
        std::vector<TimingStats> stats;
    };

    template< typename T >
    CaseResult runCase( const char* typeName, int typeTag, Pattern pattern, int size,
                        const std::vector<int>& thresholds, bool quick )
    {
        CaseResult result;
        result.typeName = typeName;
        result.patternName = patternName( pattern );
        result.size = size;
        result.thresholds = thresholds;
        result.stats.resize( thresholds.size() );

        std::vector<T> source = DataFactory<T>::make( size, pattern, makeSeed( typeTag, pattern, size ) );
        const std::less<T> comp;

        std::vector<T> reference = source;
        std::sort( reference.begin(), reference.end(), comp );
        const std::uint64_t expectedHash = hashSequence( reference );

        std::vector<T> work;
        work.reserve( source.size() );
        work = source;

        // Calibration run also warms up the CPU and the memory.
        const int probeThreshold = thresholds[thresholds.size() / 2];

        const Clock::time_point probeStart = Clock::now();
        runSort( work.data(), work.data() + work.size(), comp, probeThreshold );
        const Clock::time_point probeFinish = Clock::now();
        const double probeMs =
            std::chrono::duration<double, std::milli>( probeFinish - probeStart ).count();

        if ( hashSequence( work ) != expectedHash )
        {
            std::cerr << "error: incorrect sort result for " << typeName << " "
                      << result.patternName << " n=" << size << " threshold=" << probeThreshold << "\n";
            std::exit( EXIT_FAILURE );
        }

        int repeats = 0;
        if ( quick )
        {
            repeats = 2;
        }
        else
        {
            const double targetMs = 1200.0;
            const double roundMs = probeMs * static_cast<double>( thresholds.size() );
            repeats = static_cast<int>( targetMs / std::max( roundMs, 0.001 ) );
            repeats = std::max( 3, std::min( repeats, 8 ) );
        }
        result.repeats = repeats;

        std::vector<std::vector<double>> times( thresholds.size() );
        std::vector<std::size_t> order( thresholds.size() );
        std::iota( order.begin(), order.end(), 0 );
        std::mt19937 orderGenerator( makeSeed( 3, pattern, size ) );

        // Rounds are interleaved over all thresholds and the order is shuffled
        // every round so that CPU frequency, cache state and other drift affect
        // every threshold equally.
        for ( int round = 0; round < repeats; ++round )
        {
            std::shuffle( order.begin(), order.end(), orderGenerator );
            for ( std::size_t position = 0; position < order.size(); ++position )
            {
                const std::size_t ti = order[position];

                work = source;

                const Clock::time_point start = Clock::now();
                runSort( work.data(), work.data() + work.size(), comp, thresholds[ti] );
                const Clock::time_point finish = Clock::now();

                const double elapsedMs =
                    std::chrono::duration<double, std::milli>( finish - start ).count();
                times[ti].push_back( elapsedMs );

                if ( round == 0 && hashSequence( work ) != expectedHash )
                {
                    std::cerr << "error: incorrect sort result for " << typeName << " "
                              << result.patternName << " n=" << size
                              << " threshold=" << thresholds[ti] << "\n";
                    std::exit( EXIT_FAILURE );
                }

                g_sink += hashValue( work.front() );
                g_sink += hashValue( work[work.size() / 2] );
                g_sink += hashValue( work.back() );
            }
        }

        for ( std::size_t ti = 0; ti < thresholds.size(); ++ti )
            result.stats[ti] = summarize( times[ti] );

        std::cout << "  " << typeName << " " << result.patternName << " n=" << size
                  << " repeats=" << repeats << "\n";

        return result;
    }

    std::string formatFixed( double value, int precision )
    {
        std::ostringstream stream;
        stream.imbue( std::locale::classic() );
        stream << std::fixed << std::setprecision( precision ) << value;
        return stream.str();
    }

    std::string joinCsv( const std::vector<std::string>& fields )
    {
        std::string line;
        for ( std::size_t i = 0; i < fields.size(); ++i )
        {
            if ( i > 0 )
                line += ',';
            line += fields[i];
        }
        return line;
    }

    bool openCsv( std::ofstream& out, const std::string& path )
    {
        out.open( path.c_str() );
        if ( !out )
        {
            std::cerr << "error: cannot open '" << path << "' for writing\n";
            return false;
        }
        return true;
    }

    std::string caseFilePath( const std::string& prefix,
                              const std::string& typeName,
                              const std::string& patternName )
    {
        return prefix + "_cases_" + typeName + "_" + patternName + ".csv";
    }

    bool writeCaseFiles( const std::string& prefix,
                         const std::vector<CaseResult>& cases,
                         std::vector<std::string>& writtenFiles )
    {
        std::vector<std::pair<std::string, std::string>> groups;
        for ( const CaseResult& item : cases )
        {
            const std::pair<std::string, std::string> key( item.typeName, item.patternName );
            if ( std::find( groups.begin(), groups.end(), key ) == groups.end() )
                groups.push_back( key );
        }

        const std::vector<std::string> header = {
            "element_type",
            "pattern",
            "size",
            "threshold",
            "repeats",
            "min_ms",
            "median_ms",
            "mean_ms",
            "max_ms",
            "stddev_ms",
        };

        for ( const std::pair<std::string, std::string>& group : groups )
        {
            const std::string path = caseFilePath( prefix, group.first, group.second );
            std::ofstream out;
            if ( !openCsv( out, path ) )
                return false;

            out << joinCsv( header ) << '\n';

            for ( const CaseResult& item : cases )
            {
                if ( item.typeName != group.first || item.patternName != group.second )
                    continue;

                for ( std::size_t ti = 0; ti < item.thresholds.size(); ++ti )
                {
                    const TimingStats& stats = item.stats[ti];

                    std::vector<std::string> row( 10 );
                    row[0] = item.typeName;
                    row[1] = item.patternName;
                    row[2] = std::to_string( item.size );
                    row[3] = std::to_string( item.thresholds[ti] );
                    row[4] = std::to_string( item.repeats );
                    row[5] = formatFixed( stats.minMs, 4 );
                    row[6] = formatFixed( stats.medianMs, 4 );
                    row[7] = formatFixed( stats.meanMs, 4 );
                    row[8] = formatFixed( stats.maxMs, 4 );
                    row[9] = formatFixed( stats.stddevMs, 4 );

                    out << joinCsv( row ) << '\n';
                }
            }

            writtenFiles.push_back( path );
        }

        return true;
    }

    void printUsage( const char* program )
    {
        std::cout << "usage: " << program << " [--output PREFIX] [--quick]\n"
                  << "  --output PREFIX  prefix for CSV files (default: threshold_benchmark)\n"
                  << "                   writes PREFIX_cases_<element_type>_<pattern>.csv\n"
                  << "  --quick          smaller arrays and fewer runs for a smoke test\n";
    }
}

int main( int argc, char** argv )
{
    std::string outputPrefix = "threshold_benchmark";
    bool quick = false;

    for ( int i = 1; i < argc; ++i )
    {
        if ( std::strcmp( argv[i], "--quick" ) == 0 )
        {
            quick = true;
        }
        else if ( ( std::strcmp( argv[i], "--output" ) == 0 || std::strcmp( argv[i], "-o" ) == 0 )
                  && i + 1 < argc )
        {
            outputPrefix = argv[++i];
            const std::string suffix = ".csv";
            if ( outputPrefix.size() > suffix.size() &&
                 outputPrefix.compare( outputPrefix.size() - suffix.size(), suffix.size(), suffix ) == 0 )
                outputPrefix.erase( outputPrefix.size() - suffix.size() );
        }
        else if ( std::strcmp( argv[i], "--help" ) == 0 )
        {
            printUsage( argv[0] );
            return EXIT_SUCCESS;
        }
        else
        {
            printUsage( argv[0] );
            return EXIT_FAILURE;
        }
    }

    const std::vector<int> thresholds = {
        0, 2, 4, 6, 8, 10, 12, 16, 20, 24, 28, 32,
        36, 40, 44, 48, 52, 56, 60, 64, 80, 96, 128, 192, 256,
    };

    const std::vector<int> intSizes =
        quick ? std::vector<int>{ 5000, 50000 }
              : std::vector<int>{ 10000, 100000, 500000 };
    const std::vector<int> stringSizes =
        quick ? std::vector<int>{ 2000, 10000 }
              : std::vector<int>{ 5000, 20000, 50000 };

    std::cout << "thresholds:";
    for ( int threshold : thresholds )
        std::cout << " " << threshold;
    std::cout << " (" << thresholds.size() << " values; 0 = quick sort only)\n";
    std::cout << "int sizes:";
    for ( int size : intSizes )
        std::cout << " " << size;
    std::cout << "\nstring sizes:";
    for ( int size : stringSizes )
        std::cout << " " << size;
    std::cout << "\n\n";

    std::vector<CaseResult> cases;
    const std::size_t patternCount = sizeof( ALL_PATTERNS ) / sizeof( ALL_PATTERNS[0] );
    cases.reserve( patternCount * ( intSizes.size() + stringSizes.size() ) );

    for ( int size : intSizes )
    {
        for ( Pattern pattern : ALL_PATTERNS )
            cases.push_back( runCase<int>( "int", 1, pattern, size, thresholds, quick ) );
    }

    for ( int size : stringSizes )
    {
        for ( Pattern pattern : ALL_PATTERNS )
            cases.push_back( runCase<std::string>( "string", 2, pattern, size, thresholds, quick ) );
    }

    std::size_t recommendedIndex = 0;
    double bestTotalMs = 0.0;
    for ( std::size_t ti = 0; ti < thresholds.size(); ++ti )
    {
        double totalMs = 0.0;
        for ( const CaseResult& item : cases )
            totalMs += item.stats[ti].minMs;

        if ( ti == 0 || totalMs < bestTotalMs )
        {
            bestTotalMs = totalMs;
            recommendedIndex = ti;
        }
    }
    const int recommendedThreshold = thresholds[recommendedIndex];

    std::vector<std::string> casePaths;
    if ( !writeCaseFiles( outputPrefix, cases, casePaths ) )
        return EXIT_FAILURE;

    std::cout << "\nrecommended INSERTION_SORT_THRESHOLD = " << recommendedThreshold << "\n";
    std::cout << "  by minimum total sorting time (" << cases.size() << " cases)\n";
    std::cout << "CSV files written:\n";
    for ( const std::string& path : casePaths )
        std::cout << "  " << path << "\n";
    std::cout << "checksum: " << g_sink << "\n";

    return EXIT_SUCCESS;
}
