// c_cpp_hash_tables_benchmark/shims/llvm_densemap_backshift/shim.h
// LLVM ADT DenseMap, `densemap-backshift` branch: tombstones removed, deletion
// uses backward-shift (Knuth TAOCP 6.4 Algorithm R). Note: erase invalidates
// all iterators in this variant; the benchmark only erases by key and never
// holds an iterator across an erase, so this is safe here.

// Standard headers hoisted to global scope; DenseMap headers then included in a
// private namespace so this variant's `llvm::DenseMap` cannot ODR-collide with
// the tombstone variant in the same TU. The guarded standard headers below
// make the re-inclusion from within the namespace a no-op.
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <new>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>

namespace llvm_dm_bsh {
#include "DenseMap.h" // Pulls llvm_shim.h + DenseMapInfo.h (guards uniquified _V2).
}

#undef LLVM_LIKELY
#undef LLVM_UNLIKELY
#undef LLVM_ABI
#undef llvm_unreachable

template< typename blueprint > struct llvm_densemap_backshift
{
  using key_type = typename blueprint::key_type;
  using value_type = typename blueprint::value_type;

  // DenseMap dispatches hashing and equality through its KeyInfoT (not through
  // separate Hash/Eq template parameters), and reserves two sentinel keys.
  // getTombstoneKey() is still required by the DenseMapInfo interface even
  // though the backward-shift algorithm never stores tombstones.
  struct key_info
  {
    static key_type getEmptyKey()
    {
      if constexpr( std::is_pointer_v< key_type > )
        return reinterpret_cast< key_type >( ~uintptr_t( 0 ) );
      else
        return std::numeric_limits< key_type >::max();
    }

    static key_type getTombstoneKey()
    {
      if constexpr( std::is_pointer_v< key_type > )
        return reinterpret_cast< key_type >( ~uintptr_t( 0 ) - sizeof( void * ) );
      else
        return std::numeric_limits< key_type >::max() - 1;
    }

    // DenseMap applies const_arg_type_t to the key, so for a `char *` key type
    // it passes lookups as `const char *`. These helpers are templated to
    // accept either the stored (`char *`) or looked-up (`const char *`) form
    // and normalize back to the blueprint's key type. The const_cast is safe:
    // the blueprint only reads the key, and the backing strings are mutable.
    static key_type as_key( key_type key ) { return key; }
    template< typename T > static key_type as_key( const T *key )
    {
      return const_cast< key_type >(
        static_cast< const std::remove_pointer_t< key_type > * >( key ) );
    }

    template< typename T > static unsigned getHashValue( const T &key )
    {
      return (unsigned)blueprint::hash_key( as_key( key ) );
    }

    template< typename T1, typename T2 >
    static bool isEqual( const T1 &key_1, const T2 &key_2 )
    {
      if constexpr( std::is_pointer_v< key_type > )
      {
        key_type k1 = as_key( key_1 );
        key_type k2 = as_key( key_2 );
        // Never dereference a sentinel pointer via the blueprint comparator.
        if( k1 == k2 )
          return true;
        if( k1 == getEmptyKey() || k1 == getTombstoneKey() ||
            k2 == getEmptyKey() || k2 == getTombstoneKey() )
          return false;
        return blueprint::cmpr_keys( k1, k2 );
      }
      else
        return blueprint::cmpr_keys( key_1, key_2 );
    }
  };

  using table_type = llvm_dm_bsh::llvm::DenseMap< key_type, value_type, key_info >;

  static table_type create_table()
  {
    // DenseMap has no configurable maximum load factor.
    return table_type();
  }

  static table_type::iterator find( table_type &table, const key_type &key )
  {
    return table.find( key );
  }

  static void insert( table_type &table, const key_type &key )
  {
    table[ key ] = value_type();
  }

  static void erase( table_type &table, const key_type &key )
  {
    table.erase( key );
  }

  static table_type::iterator begin_itr( table_type &table )
  {
    return table.begin();
  }

  static bool is_itr_valid( table_type &table, table_type::iterator &itr )
  {
    return itr != table.end();
  }

  static void increment_itr( table_type &table, table_type::iterator &itr )
  {
    ++itr;
  }

  static const key_type &get_key_from_itr( table_type &table, table_type::iterator &itr )
  {
    return itr->first;
  }

  static const value_type &get_value_from_itr( table_type &table, table_type::iterator &itr )
  {
    return itr->second;
  }

  static void destroy_table( table_type &table )
  {
    // RAII handles destruction.
  }
};

template<> struct llvm_densemap_backshift< void >
{
  static constexpr const char *label = "LLVM DenseMap (R)";
  static constexpr const char *color = "rgb( 170, 110, 220 )";
  static constexpr bool tombstone_like_mechanism = false;
};
