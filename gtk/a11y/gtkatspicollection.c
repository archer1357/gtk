/* gtkatspicollection.c: Implement ATSPI's Collection interface
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * SPDX-FileCopyrightText: 2025 <two@envs.net>
 */

#include "config.h"

#include "gtkatspicollectionprivate.h"

#include "a11y/gtkatspicontextprivate.h"
#include "a11y/gtkatspiutilsprivate.h"
#include "gtkpopcountprivate.h"

struct Rule {
  gboolean can_match; // still have to xor this with invert!
  uint64_t states;
  AtspiCollectionMatchType match_states;
  GVariant *attrs;
  AtspiCollectionMatchType match_attrs;
  uint32_t roles[(ATSPI_ROLE_LAST_DEFINED + 31) / 32];
  gboolean invert_match_role;
  GVariant *ifaces;
  AtspiCollectionMatchType match_ifaces;
  gboolean invert;
};

static void
rule_finalize (struct Rule *rule)
{
  g_clear_pointer (&rule->ifaces, g_variant_unref);
  g_clear_pointer (&rule->attrs, g_variant_unref);
}

static bool
parse_rule (GVariant *v,
            struct Rule *ret,
            GError **invocation)
{
  *ret = (struct Rule){ .can_match = true };

  g_autoptr (GVariantIter) states_v = NULL, roles_v = NULL;
  AtspiCollectionMatchType match_roles; // the mode for matching roles is special, cause some values dont make sense, so we check early
  g_variant_get (v, "(aii@a{ss}iaii@asib)",
                 &states_v, &ret->match_states,
                 &ret->attrs, &ret->match_attrs,
                 &roles_v, &match_roles,
                 &ret->ifaces, &ret->match_ifaces,
                 &ret->invert);

  // check if MatchType enum values are valid
  AtspiCollectionMatchType match_modes[] = { ret->match_ifaces, ret->match_attrs, ret->match_ifaces, match_roles };
  for (int i = 0; i < G_N_ELEMENTS(match_modes); i++)
    {
      AtspiCollectionMatchType m = match_modes[i];
      if ((m < ATSPI_COLLECTION_MATCH_ALL) || (m > ATSPI_COLLECTION_MATCH_NONE))
        {
          g_set_error (invocation, G_DBUS_ERROR, G_DBUS_ERROR_INVALID_ARGS, "invalid value for AtspiCollectionMatchType");
          return false;
        }
    }

  // AT-SPI represents bit-masks for states and roles as arrays of i32

  int n_roles_in_criteria = 0;
  for (int i = 0; i < G_N_ELEMENTS(ret->roles); i++)
    n_roles_in_criteria += gtk_popcount(ret->roles[i]);
  switch (match_roles) {
    case ATSPI_COLLECTION_MATCH_ALL:
      if (n_roles_in_criteria > 1)
        {
          // required to match more than 1 role, but a node can only have one role
          ret->can_match = false;
        }
      else if (n_roles_in_criteria == 0)
        {
          // always match
          for (int i = 0; i < G_N_ELEMENTS (ret->roles); i++)
            ret->roles[i] = ~0;
        }
      break;
    case ATSPI_COLLECTION_MATCH_ANY:
      if (n_roles_in_criteria == 0)
        {
          ret->can_match = false;
        }
      break;
    case ATSPI_COLLECTION_MATCH_NONE:
      ret->invert_match_role = true;
      break;
    default: g_assert_not_reached();
    }

  // states can be packed into a u64
  uint32_t tmp; // we read the i32 into a u32 because bitmath on signed values is scary
  if (!g_variant_iter_next (states_v, "i", &tmp))
    {
      ret->states |= tmp;
      if (!g_variant_iter_next (states_v, "i", &tmp))
        {
          ret->states |= ((uint64_t) tmp) << 32;
          if (ret->match_states == ATSPI_COLLECTION_MATCH_ALL &&
              g_variant_iter_next (states_v, "i", &tmp) &&
              tmp != 0)
            {
              // client requested roles beyond what gtk knows about ...
              ret->can_match = false;
            }
        }
    }
  for (int i = 0; i < G_N_ELEMENTS (ret->roles); i++)
    {
      if (!g_variant_iter_next (roles_v, "i", &ret->roles[i]))
        break;
      // TODO: reject if too many
    }
  return true;
}

#define for_variant_s(item, container) \
  GVariantIter item##_iter; \
  g_variant_iter_init (&item##_iter, container); \
  const char *item; \
  while (g_variant_iter_next (&item##_iter, "&s", &item))

static bool
match_ifaces (GVariant *criteria, AtspiCollectionMatchType how, GVariant *what)
{
  switch (how)
    {
    case ATSPI_COLLECTION_MATCH_ALL:
      {
        for_variant_s (criterion, criteria)
          {
            bool matched = false;
            for_variant_s (one, what)
              {
                if (g_strcmp0 (criterion, one) == 0)
                  {
                    matched = true;
                    break;
                  }
              }
            if (!matched)
              return false;
          }
        return true;
      }
    case ATSPI_COLLECTION_MATCH_ANY:
      {
        for_variant_s (one, what)
          {
            for_variant_s (criterion, criteria)
              {
                if (g_strcmp0 (criterion, one) == 0)
                  return true;
              }
          }
        return false;
      }
    case ATSPI_COLLECTION_MATCH_NONE:
      return !match_ifaces(criteria, ATSPI_COLLECTION_MATCH_ALL, what);
    default:
      g_assert_not_reached();
    }
}

static bool
match_intersect (uint64_t criteria, AtspiCollectionMatchType how, uint64_t what)
{
  bool states_intersect = criteria & what;
  switch (how) {
    case ATSPI_COLLECTION_MATCH_ALL:
      return states_intersect == criteria;
      break;
    case ATSPI_COLLECTION_MATCH_ANY:
      return !!states_intersect;
      break;
    case ATSPI_COLLECTION_MATCH_NONE:
      return states_intersect == 0;
      break;
    default:
      g_assert_not_reached();
    }
}

static bool
rule_match (const struct Rule *r, GtkATContext *elem)
{
  if (!r->can_match)
    return r->invert;

  bool match = true;

  AtspiRole role = gtk_atspi_role_for_context (elem);
  g_assert_cmpint (role, <, ATSPI_ROLE_LAST_DEFINED);
  bool role_bit_in_criteria = r->roles[role / 32] >> (role % 32) & 1;
  match &= role_bit_in_criteria ^ r->invert_match_role;

  uint64_t elem_states = gtk_at_spi_context_get_states_as_u64 (GTK_AT_SPI_CONTEXT (elem));
  match &= match_intersect (elem_states, r->match_states, r->states);

  GVariant *interfaces /*unowned*/ = gtk_at_spi_context_get_interfaces (GTK_AT_SPI_CONTEXT (elem));
  match &= match_ifaces (r->ifaces, r->match_ifaces, interfaces);

  // TODO: match attrs
  return match ^ r->invert;
}

static void
maybe_collect_match (const struct Rule *rule,
                     GtkAccessible *child,
                     int *limit,
                     GVariantBuilder *ret)
{
  if (!gtk_accessible_should_present (child))
    return;

  GtkATContext *context = gtk_accessible_get_at_context (child);
  if (rule_match (rule, context))
    {
      /* as in ./gtkatspicontext.c */
      /* Realize the child ATContext in order to get its ref */
      gtk_at_context_realize (context);
      g_variant_builder_add_value (ret, gtk_at_spi_context_to_ref (GTK_AT_SPI_CONTEXT (context)));
      *limit -= 1;
    }
}
static void
collect_matches (GtkAccessible *parent,
                 const struct Rule *rule,
                 AtspiCollectionSortOrder sortby,
                 int limit,
                 GVariantBuilder *ret)
{
  switch (sortby)
    {
    case ATSPI_COLLECTION_SORT_ORDER_CANONICAL:
      for (GtkAccessible *child = gtk_accessible_get_first_accessible_child (parent);
           child != NULL && limit > 0;
           child = gtk_accessible_get_next_accessible_sibling (child))
        {
          maybe_collect_match (rule, child, &limit, ret);
          g_object_unref (child);
        }
      break;
    case ATSPI_COLLECTION_SORT_ORDER_REVERSE_CANONICAL:
      // XXX: try to find a more efficient way to do it than collect an array
      {
        g_autoptr (GPtrArray) collected = g_ptr_array_new_with_free_func (g_object_unref);
        for (GtkAccessible *child = gtk_accessible_get_first_accessible_child (parent);
             child != NULL;
             child = gtk_accessible_get_next_accessible_sibling (child))
          {
            g_ptr_array_add (collected, child);
          }
        for (int i = collected->len - 1; i >= 0 && limit > 0; i--)
          {
            maybe_collect_match (rule, g_ptr_array_index (collected, i), &limit, ret);
          }
      } break;
    default:
      g_assert_not_reached ();
    }
}

static void
collection_handle_method (GDBusConnection       *connection,
                         const gchar           *sender,
                         const gchar           *object_path,
                         const gchar           *interface_name,
                         const gchar           *method_name,
                         GVariant              *parameters,
                         GDBusMethodInvocation *invocation,
                         gpointer               user_data)
{
  GtkAtSpiContext *self = user_data;
  GtkAccessible *accessible = gtk_at_context_get_accessible ((GtkATContext*)self);

  if (g_strcmp0 (method_name, "GetMatches") == 0)
    {
      GVariant *rule_v;
      int limit;
      gboolean traverse;
      AtspiCollectionSortOrder sortby;
      g_variant_get (parameters, "(ruib)", &rule_v, &sortby, &limit, &traverse);

      // from orca code
      // > The final argument, traverse, is not supported but is expected
      (void)traverse;

      // > 0 means no limit on the number of results
      if (limit == 0)
        limit = INT32_MAX;

      struct Rule rule;
      GError *error;
      if (parse_rule (rule_v, &rule, &error))
        {
          GVariantBuilder ret;
          g_variant_builder_init (&ret, G_VARIANT_TYPE ("a(so)"));
          collect_matches (accessible, &rule, sortby, limit, &ret);
          g_dbus_method_invocation_return_value (invocation, g_variant_new ("(@a(so))", g_variant_builder_end (&ret)));
        }
      else
        {
          g_dbus_method_invocation_return_gerror (invocation, error);
        }
      rule_finalize(&rule);
    }
  else if (g_strcmp0 (method_name, "GetMatchesTo") == 0 ||
           g_strcmp0 (method_name, "GetMatchesFrom") == 0)
    {
      // TODO: find some client that actually uses those (orca doesnt), implement and test with that client
      g_dbus_method_invocation_return_error_literal (invocation, G_DBUS_ERROR, G_DBUS_ERROR_NOT_SUPPORTED, "");
      // empty error, same as ./gtkatspicomponent.c does
    }
  else if (g_strcmp0 (method_name, "GetActiveDescendant") == 0)
    {
      // XXX: ???
      // in at-spi2-core docs :
      // >Returns the active descendant of the given object. Not currently implemented in libatspi.
      g_dbus_method_invocation_return_error_literal (invocation, G_DBUS_ERROR, G_DBUS_ERROR_NOT_SUPPORTED, "");
    }
}
static const GDBusInterfaceVTable collection_vtable = {
  collection_handle_method,
};

const GDBusInterfaceVTable *
gtk_atspi_get_collection_vtable (GtkAccessible *accessible)
{
  return &collection_vtable;
}
