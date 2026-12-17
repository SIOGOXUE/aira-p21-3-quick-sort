#pragma once

#include <cassert>
#include <cstddef>
#include <utility>

constexpr int INSERTION_SORT_THRESHOLD = 48;

template< typename T, typename Compare >
T median_( const T& first, const T& middle, const T& last, const Compare& comp )
{
    if ( comp( first, middle ) )
    {
        if ( comp( middle, last ) )
            return middle;
        if ( comp( first, last ) )
            return last;
        return first;
    }

    if ( comp( first, last ) )
        return first;
    if ( comp( middle, last ) )
        return last;
    return middle;
}

template< typename T, typename Compare >
T* partition_( T* first, T* last, const Compare& comp )
{
    T* middle = first + ( last - first ) / 2;
    const T median = median_( *first, *middle, *( last - 1 ), comp );

    T* left = first;
    T* right = last - 1;
    while ( true )
    {
        while ( left <= right && comp( *left, median ) )
            ++left;
        while ( left <= right && comp( median, *right ) )
            --right;

        if ( left > right )
            break;
        if ( left != right )
            std::swap( *left, *right );

        ++left;
        --right;
    }

    return left;
}

template< typename T, typename Compare >
void isort( T* first, T* last, const Compare& comp )
{
    assert( first <= last );

    if ( first == last )
        return;

    for ( T* current = first + 1; current < last; ++current )
    {
        T value( std::move( *current ) );

        T* position = current;
        while ( position > first && comp( value, *( position - 1 ) ) )
        {
            *position = std::move( *( position - 1 ) );
            --position;
        }

        *position = std::move( value );
    }
}

template< typename T, typename Compare >
void sort( T* first, T* last, const Compare& comp )
{
    assert( first <= last );

    while ( last - first > INSERTION_SORT_THRESHOLD )
    {
        T* pivot = partition_( first, last, comp );
        const std::ptrdiff_t leftSize = pivot - first;
        const std::ptrdiff_t rightSize = last - pivot;

        if ( leftSize < rightSize )
        {
            sort( first, pivot, comp );
            first = pivot;
        }
        else
        {
            sort( pivot, last, comp );
            last = pivot;
        }
    }

    isort( first, last, comp );
}
