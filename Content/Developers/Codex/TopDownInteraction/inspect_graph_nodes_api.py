import unreal
print('DELEGATE_FN',unreal.BlueprintEditorLibrary.set_create_delegate_function.__doc__)
print('GRAPH_NODE_METHODS',[x for x in dir(unreal.BlueprintGraphEditor) if any(k in x for k in ['node','cast'])])
print('PIN_METHODS',[x for x in dir(unreal.BlueprintGraphPin) if any(k in x for k in ['object','value','type'])])
