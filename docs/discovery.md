# Discovery

The Discovery profile and its configurations have been removed.

<a id="install-discovery"></a>

Discovery installation instructions no longer apply.

## Collect and export a capture

T.Flow and InspirAIR retain DEBUG raw stream logging. T.One retains its
[developer raw logging](development.md#logging-and-usb-observation).
Collect network logs privately, using your existing configuration:

```sh
esphome logs my-gateway.yaml --device GATEWAY_IP > capture-private.log
```

The shared [extractor](../scripts/extract-stream.py) selects stream records
and supported historical capture records, preserves replay duplicates and rejects
malformed or truncated records. It does not redact payloads.

```sh
python3 scripts/extract-stream.py capture-private.log > capture.jsonl
```

Logs and boot replay buffers are bounded; exports do not establish losslessness.
Keep original logs and exports private until reviewed for sensitive data. See the
[research evidence guide](../research/reports/README.md#reproduce-and-contribute-evidence).
