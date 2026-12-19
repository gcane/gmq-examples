#!/bin/sh
# Issue a GMQ device certificate for each NAME. The private key is generated
# here and never sent: only a CSR goes to the portal.
#
#   export GMQ_PROVISION_KEY=gmqk_...      # API key with the "provision" scope
#   ./provision/provision.sh sensor-01 [sensor-02 ...]
#
# Writes certs/<name>/: device.key, device.pem, broker-ca.pem, connection.env
# Needs: openssl, curl, jq.
set -eu

portal=${GMQ_PORTAL:-https://greatmqtt.com}
out=${GMQ_CERTS:-certs}
: "${GMQ_PROVISION_KEY:?set GMQ_PROVISION_KEY to an API key with the provision scope}"
[ $# -gt 0 ] || { echo "usage: $0 NAME [NAME...]" >&2; exit 2; }
for tool in openssl curl jq; do
	command -v $tool >/dev/null || { echo "$tool is required" >&2; exit 1; }
done

fail=0
for name in "$@"; do
	# Same rule as the API: 1-64 letters, digits, '.', '_' and '-'.
	if ! printf '%s' "$name" | grep -Eq '^[A-Za-z0-9][A-Za-z0-9._-]{0,63}$'; then
		echo "$name: invalid name (1-64 letters, digits, '.', '_', '-')" >&2; fail=1; continue
	fi
	dir=$out/$name
	if [ -e "$dir/device.pem" ]; then
		echo "$name: $dir/device.pem already exists, skipped" >&2; continue
	fi
	mkdir -p "$dir"
	[ -e "$dir/device.key" ] || (umask 077 && openssl ecparam -name prime256v1 -genkey -noout -out "$dir/device.key")
	csr=$(openssl req -new -key "$dir/device.key" -subj "/CN=$name")

	resp=$(jq -n --arg name "$name" --arg csr "$csr" '{name: $name, csr: $csr}' |
		curl -sS -X POST "$portal/api/v1/provision" \
			-H "Authorization: Bearer $GMQ_PROVISION_KEY" -H 'Content-Type: application/json' \
			--data-binary @- -w '\n%{http_code}')
	code=$(printf '%s' "$resp" | tail -n 1)
	body=$(printf '%s' "$resp" | sed '$d')
	if [ "$code" != 201 ]; then
		msg=$(printf '%s' "$body" | jq -r '.error // empty' 2>/dev/null || true)
		case $code in
		401) hint="the API key is wrong or revoked" ;;
		402) hint="the plan's device limit is reached: revoke a device in the portal" ;;
		403) hint="the API key lacks the provision scope" ;;
		409) hint="a valid certificate with this name exists: revoke it first, or pick another name" ;;
		429) hint="too many requests: wait a minute" ;;
		*) hint="" ;;
		esac
		echo "$name: HTTP $code ${msg:-}${hint:+ ($hint)}" >&2; fail=1; continue
	fi

	printf '%s' "$body" | jq -r .certificate >"$dir/device.pem"
	ca=$(printf '%s' "$body" | jq -r '.broker_ca // empty')
	[ -z "$ca" ] || printf '%s\n' "$ca" >"$dir/broker-ca.pem"
	addr=$(printf '%s' "$body" | jq -r .broker_address)
	{
		echo "GMQ_HOST=${addr%:*}"
		echo "GMQ_PORT=${addr##*:}"
		echo "GMQ_CLIENT_ID=$(printf '%s' "$body" | jq -r .client_id)"
	} >"$dir/connection.env"
	echo "$name: issued, files in $dir/"
done
exit $fail
