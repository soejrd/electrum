/* SPDX-License-Identifier: MIT
 * Observe dispatched trigs for panel feedback; delegate audio events unchanged.
 */
MDPanelFeedbackSink {
    var sink, callback;
    *new { |sink, callback| ^super.new.init(sink, callback) }
    init { |target, observer| sink = target; callback = observer }
    emitBlock { |time, block|
        sink.emitBlock(time, block);
        callback.value(block);
    }
    release { sink.release }
}
